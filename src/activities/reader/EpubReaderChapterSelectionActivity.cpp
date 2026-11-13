#include "EpubReaderChapterSelectionActivity.h"

#include <FontCacheManager.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <string>

#include "MappedInputManager.h"
#include "components/UIScale.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

EpubReaderChapterSelectionActivity::EpubReaderChapterSelectionActivity(GfxRenderer& renderer,
                                                                       MappedInputManager& mappedInput,
                                                                       const std::shared_ptr<Epub>& epub,
                                                                       const int currentTocIndex,
                                                                       std::optional<BookInfo> bookInfo)
    : UiListActivity("EpubReaderChapterSelection", renderer, mappedInput),
      bookInfo(bookInfo),
      epub(epub),
      currentTocIndex(currentTocIndex) {}

void EpubReaderChapterSelectionActivity::onEnter() {
  // Book info is always portrait, whatever the reader's orientation; onExit
  // hands the reader back its own.
  savedOrientation = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  UiListActivity::onEnter();

  // The reader underneath pins its page-render glyph arenas while this
  // overlay is up. clearCache() is heap-adaptive: below the retention floor
  // it frees them (the next page render's PrewarmScope rebuilds them at
  // normal page-turn cost), giving this list room to keep every row's
  // fallback glyphs resident — otherwise each repaint re-reads the visible
  // rows' glyphs from SD.
  if (auto* fcm = renderer.getFontCacheManager()) {
    fcm->clearCache();
  }

  if (!epub) {
    return;
  }

  buildInfoRows();
  // Everything scrolls with the chapters; the initial viewport opens on the
  // reading rows, never on the chapter being read.
  // Current-chapter emphasis is independent of the navigation selection.
  nav.reset();
  windowStart = -1;
}

void EpubReaderChapterSelectionActivity::buildInfoRows() {
  info.clear();
  const char* heading = nullptr;
  auto add = [&](std::string label, std::string subtitle = {}, const uint8_t maxLines = 1, const bool bold = false) {
    if (label.empty()) return;
    InfoRow row;
    row.label = std::move(label);
    row.subtitle = std::move(subtitle);
    row.heading = heading;
    row.bold = bold;
    row.maxLines = maxLines;
    info.push_back(std::move(row));
    heading = nullptr;
  };
  constexpr uint8_t PARAGRAPH = 16;
  char part[128];

  if (bookInfo) {
    heading = tr(STR_READING_HEADING);
    snprintf(part, sizeof(part), tr(STR_BOOK_PROGRESS_PERCENT), bookInfo->progressPercent);
    add(part);
    if (bookInfo->estimatedBookPages > 0) {
      snprintf(part, sizeof(part), tr(STR_BOOK_ESTIMATED_PAGES), bookInfo->estimatedBookPages);
      add(part);
    }
    if (bookInfo->chapterPages > 0) {
      snprintf(part, sizeof(part), tr(STR_CHAPTER_PAGE_POSITION), bookInfo->currentPage, bookInfo->chapterPages);
      add(part);
    }
  }

  Epub::BookNotes notes;
  epub->loadBookNotes(notes);

  heading = tr(STR_BOOK_HEADING);
  add(epub->getTitle(), epub->getAuthor(), 4, true);
  std::string facts = notes.year;
  auto join = [&facts](const std::string& piece) {
    if (piece.empty()) return;
    if (!facts.empty()) facts += " \xC2\xB7 ";
    facts += piece;
  };
  join(notes.original);
  if (!notes.translator.empty()) {
    snprintf(part, sizeof(part), tr(STR_TRANSLATED_BY), notes.translator.c_str());
    join(part);
  }
  add(std::move(facts), {}, 3);
  add(std::move(notes.about), {}, PARAGRAPH);
  add(std::move(notes.anecdote), {}, PARAGRAPH);

  if (!notes.authorBio.empty() || !notes.authorLife.empty()) {
    heading = tr(STR_AUTHOR_HEADING);
    add(epub->getAuthor(), std::move(notes.authorLife), 2, true);
    add(std::move(notes.authorBio), {}, PARAGRAPH);
  }

  heading = tr(STR_RECOMMENDED_HEADING);
  for (const auto& entry : notes.recommended) {
    // "Title|Author|Why": the title reads as the row, author and reason beneath.
    const size_t first = entry.find('|');
    const size_t second = first == std::string::npos ? std::string::npos : entry.find('|', first + 1);
    std::string title = entry.substr(0, first);
    std::string detail;
    if (first != std::string::npos) {
      detail = entry.substr(first + 1, second == std::string::npos ? std::string::npos : second - first - 1);
      if (second != std::string::npos) detail += " \xE2\x80\x94 " + entry.substr(second + 1);
    }
    add(std::move(title), std::move(detail), 2);
  }

  infoRows = static_cast<int>(info.size());
}

void EpubReaderChapterSelectionActivity::onExit() {
  UiListActivity::onExit();
  renderer.setOrientation(savedOrientation);
}

// Materialize the ListItem/label window starting at `start` (clamped). TOC
// entries are SD LUT reads (getTocItem), so this runs only when the viewport
// leaves the current window. Finishes with a batch prewarm of the window's
// CJK fallback glyphs -- one bounded SD pass per list page; repaints inside
// the window stay RAM-only.
void EpubReaderChapterSelectionActivity::refreshTocWindow(const int start) {
  const int total = listCount();
  int clamped = start;
  if (clamped > total - TOC_WINDOW) clamped = total - TOC_WINDOW;
  if (clamped < 0) clamped = 0;
  if (clamped == windowStart) return;

  windowCount = total - clamped < TOC_WINDOW ? total - clamped : TOC_WINDOW;
  for (int i = 0; i < windowCount; i++) {
    const int index = clamped + i;
    fui::ListItem item;
    if (index < infoRows) {
      const InfoRow& row = info[index];
      item.label = row.label.c_str();
      if (!row.subtitle.empty()) item.subtitle = row.subtitle.c_str();
      item.sectionHeading = row.heading;
      item.bold = row.bold;
      item.labelMaxLines = row.maxLines;
      item.enabled = false;
      item.actionValue = static_cast<int16_t>(index);
      windowItems[i] = item;
      continue;
    }
    const auto tocItem = epub->getTocItem(index - infoRows);
    std::string indent(tocItem.level > 0 ? (tocItem.level - 1) * 2 : 0, ' ');
    windowLabels[i] = indent + tocItem.title;
    if (index == infoRows) item.sectionHeading = tr(STR_CHAPTERS_HEADING);
    // Selection uses an underline; bold is reserved for titles and headings.
    if (index - infoRows == currentTocIndex) item.state = fui::StateSelected;
    item.label = windowLabels[i].c_str();
    item.actionValue = static_cast<int16_t>(index);
    windowItems[i] = item;
  }
  windowStart = clamped;

  struct PrewarmCtx {
    const fui::ListItem* items;
    int count;
  } prewarmCtx{windowItems, windowCount};
  renderer.prewarmFallbackText(
      uiScaleSpec().bodyFontId,
      [](const void* ctx, uint32_t i) -> const char* {
        const auto* c = static_cast<const PrewarmCtx*>(ctx);
        return i < static_cast<uint32_t>(c->count) ? c->items[i].label : nullptr;
      },
      &prewarmCtx, static_cast<uint32_t>(windowCount));
}

void EpubReaderChapterSelectionActivity::activateIndex(const int index) {
  if (index < infoRows || index >= listCount()) {
    return;
  }
  // The activated row leaves this screen (finish); a lingering flash would gray
  // an unrelated element on the next render.
  app.clearTapFlash();
  nav.selected = index;
  const auto tocItem = epub->getTocItem(index - infoRows);
  if (tocItem.spineIndex == -1) {
    ActivityResult result;
    result.isCancelled = true;
    setResult(std::move(result));
    finish();
  } else {
    setResult(ChapterResult{tocItem.spineIndex, tocItem.anchor});
    finish();
  }
}

bool EpubReaderChapterSelectionActivity::handleButtons() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    ActivityResult result;
    result.isCancelled = true;
    setResult(std::move(result));
    finish();
    return true;
  }

  if (!epub) {
    return true;
  }

  return false;
}

void EpubReaderChapterSelectionActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  // Content: the safe area minus the header band drawChrome paints the title in.
  screen.setContentMarginFromScreen(fui::Insets{
      static_cast<int16_t>(safe.y + metrics.topPadding + metrics.headerHeight),
      static_cast<int16_t>(renderer.getScreenWidth() - (safe.x + safe.width)),
      static_cast<int16_t>(renderer.getScreenHeight() - (safe.y + safe.height)), static_cast<int16_t>(safe.x)});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  if (!epub) {
    return;
  }
  if (listCount() == 0) {
    screen.centeredText(tr(STR_NO_CHAPTERS), screen.theme().bodyText);
    return;
  }

  fui::ListProps props;
  props.count = static_cast<uint16_t>(listCount());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.labelText = screen.theme().bodyText;
  props.labelText.bold = false;
  props.labelText.maxLines = 1;  // long chapters stay inline, with ellipsis
  props.subtitleText = screen.theme().smallText;
  props.subtitleText.bold = false;
  props.subtitleText.maxLines = 3;
  props.headerText = screen.theme().bodyText;
  props.headerText.bold = true;
  props.headerUnderline = false;
  props.sectionGap = static_cast<int16_t>(screen.theme().spaceLg * 3);
  props.rowGap = screen.theme().spaceSm;
  // Keep selection text-weight neutral, with a text-sized underline rather
  // than a full-width rule that could be mistaken for a section divider.
  props.rowStyles = fui::defaultListRowStyles();
  props.rowStyles.selected = props.rowStyles.focused = props.rowStyles.active = props.rowStyles.normal;
  props.underlineActive = true;
  props.underlineFitsText = true;
  // Rows align with the title and the Chapters heading: no marker gutter.
  props.sidePadding = screen.theme().headerSidePadding;
  props.rowInset = 0;
  syncListViewport(screen, props);
  // Materialize the row window for the final viewport (syncListViewport just
  // applied follow/clamping to nav.top) and hand list() the window with its
  // absolute base index.
  refreshTocWindow(nav.top);
  props.items = windowItems;
  props.itemsWindowCount = static_cast<uint16_t>(windowCount);
  props.itemsWindowFirst = static_cast<uint16_t>(windowStart);
  screen.list(props);
}

void EpubReaderChapterSelectionActivity::drawChrome() {
  // The book title moves into the body; the header names the section.
  GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer, true, false),
                 bookInfo ? tr(STR_BOOK_INFO) : tr(STR_SELECT_CHAPTER));
}
