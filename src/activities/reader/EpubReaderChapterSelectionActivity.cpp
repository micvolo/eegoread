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

  // Give each reading metric its own row below the title and author.
  infoRows = 1;
  if (bookInfo) {
    char part[96];
    snprintf(part, sizeof(part), tr(STR_BOOK_PROGRESS_PERCENT), bookInfo->progressPercent);
    infoLines[infoRows++ - 1] = part;
    if (bookInfo->estimatedBookPages > 0) {
      snprintf(part, sizeof(part), tr(STR_BOOK_ESTIMATED_PAGES), bookInfo->estimatedBookPages);
      infoLines[infoRows++ - 1] = part;
    }
    if (bookInfo->chapterPages > 0) {
      snprintf(part, sizeof(part), tr(STR_CHAPTER_PAGE_POSITION), bookInfo->currentPage, bookInfo->chapterPages);
      infoLines[infoRows++ - 1] = part;
    }
  }
  // Title, author and metrics all scroll with the chapters.
  // Initial viewport follows the book details, never the chapter being read.
  // Current-chapter emphasis is independent of the navigation selection.
  nav.reset();
  windowStart = -1;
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
    if (index == 0) {
      // Full title, author small underneath.
      windowLabels[i] = epub->getTitle();
      item.bold = true;
      item.labelMaxLines = 4;
      item.enabled = false;
      if (!epub->getAuthor().empty()) item.subtitle = epub->getAuthor().c_str();
    } else if (index < infoRows) {
      windowLabels[i] = infoLines[index - 1];
      item.enabled = false;
      item.gapBefore = index == 1;
    } else {
      const auto tocItem = epub->getTocItem(index - infoRows);
      std::string indent(tocItem.level > 0 ? (tocItem.level - 1) * 2 : 0, ' ');
      windowLabels[i] = indent + tocItem.title;
      if (index == infoRows) {
        item.sectionHeading = tr(STR_CHAPTERS_HEADING);
        item.gapBefore = true;
      }
      // Selection uses an underline; bold is reserved for titles and headings.
      if (index - infoRows == currentTocIndex) item.state = fui::StateSelected;
    }
    item.label = windowLabels[i].c_str();
    item.actionValue = static_cast<int16_t>(index);
    windowItems[i] = item;
  }
  windowStart = clamped;

  struct PrewarmCtx {
    const std::string* labels;
    int count;
  } prewarmCtx{windowLabels, windowCount};
  renderer.prewarmFallbackText(
      uiScaleSpec().bodyFontId,
      [](const void* ctx, uint32_t i) -> const char* {
        const auto* c = static_cast<const PrewarmCtx*>(ctx);
        return i < static_cast<uint32_t>(c->count) ? c->labels[i].c_str() : nullptr;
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
