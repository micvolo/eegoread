#include "EpubReaderChapterSelectionActivity.h"

#include <FontCacheManager.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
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
  layout = Layout{};
  scrollY = 0;
  pendingScroll = 0;
}

void EpubReaderChapterSelectionActivity::buildInfoRows() {
  info.clear();
  const char* heading = nullptr;
  bool gap = false;
  auto add = [&](std::string label, std::string subtitle = {}, const uint8_t maxLines = 1, const bool bold = false) {
    if (label.empty()) return;
    InfoRow row;
    row.label = std::move(label);
    row.subtitle = std::move(subtitle);
    row.heading = heading;
    row.gapBefore = gap;
    row.bold = bold;
    row.maxLines = maxLines;
    info.push_back(std::move(row));
    heading = nullptr;
    gap = false;
  };
  constexpr uint8_t PARAGRAPH = 16;
  char part[128];

  chapterTitle.clear();
  if (bookInfo && currentTocIndex >= 0 && currentTocIndex < epub->getTocItemsCount()) {
    chapterTitle = epub->getTocItem(currentTocIndex).title;
  }

  Epub::BookNotes notes;
  epub->loadBookNotes(notes);

  // The bold title and the bold author name open their sections: no headings.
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
    gap = true;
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
      item.gapBefore = row.gapBefore;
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
  if (index < infoRows || index < firstTappable || index >= listCount()) {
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

bool EpubReaderChapterSelectionActivity::handleCustomInput() {
  if (!epub) return false;
  int direction = 0;
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::PageForward)) direction = 1;
  if (mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::PageBack)) direction = -1;
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up) direction = 1;
  if (swipe == MappedInputManager::SwipeDir::Down) direction = -1;
  if (direction == 0) return false;
  const int current = publishedScrollY.load() + pendingScroll.load();
  const int limit = maxScrollY.load();
  if ((direction < 0 && current <= 0) || (direction > 0 && current >= limit)) return true;
  // Keep half the sheet in view, so clipped notes and chapters can be
  // brought fully into view without jumping past the surrounding text.
  const int step = std::max(1, viewportHeight / 2);
  pendingScroll += direction * step;
  requestUpdate();
  return true;
}

// Top of row `index`'s content on the sheet (its section gap lies above).
int EpubReaderChapterSelectionActivity::rowStart(const int index) const {
  const int measured = static_cast<int>(layout.starts.size());
  if (index < measured) return layout.starts[index];
  return layout.tocSecond + (index - measured) * layout.tocStride;
}

// Last row whose content starts at or above y on the sheet.
int EpubReaderChapterSelectionActivity::rowAt(const int y) const {
  const int measured = static_cast<int>(layout.starts.size());
  if (y >= layout.tocSecond && layout.tocStride > 0 && listCount() > measured) {
    return std::min(listCount() - 1, measured + (y - layout.tocSecond) / layout.tocStride);
  }
  int row = 0;
  for (int i = 0; i < measured && layout.starts[i] <= y; ++i) row = i;
  return row;
}

// Mirrors list()'s cursor: a row's section gap is skipped when it is the
// viewport's top row, so a row's start excludes it and list() can be placed
// at (row start - scroll) with that row as its top.
void EpubReaderChapterSelectionActivity::measureLayout(UiScreen& screen, const fui::ListProps& props,
                                                       const int16_t width) {
  auto& target = screen.target();
  const int rowGap = props.rowGap > 0 ? props.rowGap : 0;
  const int headerH = target.lineHeight(props.headerText.font) + 4;
  layout.starts.clear();
  int cursor = layout.gridHeight;
  auto place = [&](const int index, const fui::ListItem& item) {
    const bool heading = item.sectionHeading && item.sectionHeading[0];
    if (index > 0 && (heading || item.gapBefore)) cursor += props.sectionGap;
    layout.starts.push_back(cursor);
    if (heading) cursor += headerH + rowGap;
    const int height = fui::measureListRow(target, screen.frame().assets(), width, props, item).height;
    cursor += height + rowGap;
    return height;
  };
  for (int i = 0; i < infoRows; ++i) {
    const InfoRow& row = info[i];
    fui::ListItem item;
    item.label = row.label.c_str();
    if (!row.subtitle.empty()) item.subtitle = row.subtitle.c_str();
    item.sectionHeading = row.heading;
    item.gapBefore = row.gapBefore;
    item.bold = row.bold;
    item.labelMaxLines = row.maxLines;
    place(i, item);
  }
  const int chapters = epub->getTocItemsCount();
  if (chapters > 0) {
    fui::ListItem item;
    item.label = "M";
    item.sectionHeading = tr(STR_CHAPTERS_HEADING);
    layout.rowHeights = place(infoRows, item);
    layout.tocStride = layout.rowHeights + rowGap;
    layout.tocSecond = cursor;
    cursor += (chapters - 1) * layout.tocStride;
  } else {
    layout.tocSecond = cursor;
  }
  layout.total = cursor > rowGap ? cursor - rowGap : cursor;
  layout.ready = true;
}

void EpubReaderChapterSelectionActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  // No button hints on a touch panel: the sheet runs to the screen's edge.
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  const Rect header = headerRect();
  // The viewport starts just under the title: the air the full header band
  // kept above the content is now room the sheet scrolls into.
  screen.setContentMarginFromScreen(fui::Insets{
      static_cast<int16_t>(header.y + header.height + metrics.verticalSpacing + 7),
      static_cast<int16_t>(renderer.getScreenWidth() - (safe.x + safe.width)),
      static_cast<int16_t>(renderer.getScreenHeight() - (safe.y + safe.height)), static_cast<int16_t>(safe.x)});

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
  props.scrollIndicator = false;  // drawn below, in pixels of the sheet
  props.partialTrailingRow = true;
  props.partialTrailingMinHeight = 1;  // text runs to the screen's edge
  props = screen.resolveListProps(props);

  auto& target = screen.target();
  const fui::Rect view = screen.body();
  // The bar's strip stays reserved on every page so rows never reflow.
  const int16_t strip = static_cast<int16_t>(props.scrollIndicatorWidth + props.scrollIndicatorInset + 2);
  fui::Rect rows = view;
  rows.width = static_cast<int16_t>(rows.width - strip);
  if (props.scrollIndicatorSide == 1) rows.x = static_cast<int16_t>(rows.x + strip);
  if (!layout.ready) {
    layout.gridHeight = bookInfo ? drawReadingGrid(screen, -1) : 0;
    measureLayout(screen, props, rows.width);
  }

  viewportHeight = view.height;
  const int maxScroll = std::max(0, layout.total - view.height);
  scrollY = std::clamp(scrollY + pendingScroll.exchange(0), 0, maxScroll);
  publishedScrollY.store(scrollY);
  maxScrollY.store(maxScroll);

  const fui::Rect previousClip = target.clipRect();
  target.setClipRect(view);
  // The reading grid opens the sheet and scrolls away with it.
  if (bookInfo && scrollY < layout.gridHeight) drawReadingGrid(screen, static_cast<int16_t>(view.y - scrollY));
  const int top = rowAt(scrollY);
  const int topY = view.y + rowStart(top) - scrollY;
  // The first chapter includes the section heading in rowStart(), but the
  // heading is not part of its tap target. Judge clipping on the label.
  const int labelY = topY + (top == infoRows ? target.lineHeight(props.headerText.font) + 4 + props.rowGap : 0);
  firstTappable = labelY - view.y < -layout.rowHeights / 2 ? top + 1 : top;
  refreshTocWindow(top);
  props.topIndex = static_cast<uint16_t>(top);
  props.externalViewport = true;
  props.items = windowItems;
  props.itemsWindowCount = static_cast<uint16_t>(windowCount);
  props.itemsWindowFirst = static_cast<uint16_t>(windowStart);
  fui::list(screen.frame(),
            fui::Rect{rows.x, static_cast<int16_t>(topY), rows.width, static_cast<int16_t>(view.bottom() - topY)},
            props);
  target.setClipRect(previousClip);
  if (layout.total > view.height) {
    fui::drawListScrollIndicator(target, view, static_cast<uint32_t>(layout.total),
                                 static_cast<uint32_t>(view.height), static_cast<uint32_t>(scrollY),
                                 props.scrollIndicatorWidth, props.scrollIndicatorSide, props.scrollIndicatorInset);
  }
}

// Where the reader is, set as a small grid of hairlines:
//
//   ─────────────────────────────
//   128            │ 42%
//   of 305 pages   │ read
//   ─────────────────────────────
//   Chapter title          3 / 12
//   ─────────────────────────────
//
// Page and percentage carry the weight; the chapter sits beneath, smaller.
// Returns the grid's height plus the gap beneath it; top < 0 only measures.
int EpubReaderChapterSelectionActivity::drawReadingGrid(UiScreen& screen, const int16_t top) {
  const auto& theme = screen.theme();
  auto& target = screen.target();
  const fui::Paint ink = fui::Paint::solid(fui::Color::Black);

  fui::TextStyle figure = theme.bodyText;
  figure.bold = true;
  fui::TextStyle label = theme.smallText;
  label.bold = false;
  const int16_t figureHeight = target.lineHeight(figure.font);
  const int16_t labelHeight = target.lineHeight(label.font);
  const int16_t pad = theme.spaceLg;
  const bool hasPage = bookInfo->bookPage > 0;
  const bool hasChapter = !chapterTitle.empty() || bookInfo->chapterPages > 0;
  const int16_t cellsHeight = static_cast<int16_t>(pad + figureHeight + labelHeight + pad);
  const int16_t chapterHeight = hasChapter ? static_cast<int16_t>(pad + labelHeight + pad) : 0;

  const int16_t bandHeight = static_cast<int16_t>(cellsHeight + chapterHeight + 2);
  const int height = bandHeight + theme.spaceLg * 3;
  if (top < 0) return height;
  const fui::Rect body = screen.body();
  const fui::Rect band{body.x, top, body.width, bandHeight};
  const int16_t left = static_cast<int16_t>(band.x + theme.headerSidePadding);
  const int16_t right = static_cast<int16_t>(band.x + band.width - theme.headerSidePadding);
  const int16_t width = static_cast<int16_t>(right - left);
  auto rule = [&](const int16_t y) { target.fill(fui::Rect{left, y, width, 1}, ink); };

  int16_t y = band.y;
  rule(y);
  const int16_t mid = static_cast<int16_t>(left + width / 2);
  char figureText[24];
  char labelText[64];
  auto cell = [&](const int16_t x, const int16_t w, const char* big, const char* small) {
    target.text(fui::Rect{x, static_cast<int16_t>(y + pad), w, figureHeight}, big, figure);
    target.text(fui::Rect{x, static_cast<int16_t>(y + pad + figureHeight), w, labelHeight}, small, label);
  };
  const int16_t percentX = hasPage ? static_cast<int16_t>(mid + pad) : left;
  if (hasPage) {
    snprintf(figureText, sizeof(figureText), "%d", bookInfo->bookPage);
    snprintf(labelText, sizeof(labelText), tr(STR_BOOK_PAGE_OF), bookInfo->estimatedBookPages);
    cell(left, static_cast<int16_t>(mid - pad - left), figureText, labelText);
    target.fill(fui::Rect{mid, static_cast<int16_t>(y + 1), 1, static_cast<int16_t>(cellsHeight)}, ink);
  }
  snprintf(figureText, sizeof(figureText), "%d%%", bookInfo->progressPercent);
  cell(percentX, static_cast<int16_t>(right - percentX), figureText, tr(STR_BOOK_READ));
  y = static_cast<int16_t>(y + 1 + cellsHeight);
  rule(y);

  if (hasChapter) {
    const fui::Rect line{left, static_cast<int16_t>(y + 1 + pad), width, labelHeight};
    int16_t pagesWidth = 0;
    if (bookInfo->chapterPages > 0) {
      snprintf(labelText, sizeof(labelText), "%d / %d", bookInfo->currentPage, bookInfo->chapterPages);
      pagesWidth = target.measureText(label.font, labelText, label).width;
      fui::TextStyle pages = label;
      pages.align = fui::TextAlign::Right;
      target.text(line, labelText, pages);
    }
    if (!chapterTitle.empty()) {
      const int16_t titleWidth = static_cast<int16_t>(width - (pagesWidth > 0 ? pagesWidth + pad : 0));
      target.text(fui::Rect{left, line.y, titleWidth, labelHeight}, chapterTitle.c_str(), label);
    }
    y = static_cast<int16_t>(y + 1 + chapterHeight);
    rule(y);
  }
  return height;
}

Rect EpubReaderChapterSelectionActivity::headerRect() const {
  return UITheme::getInstance().getHeaderRect(renderer, false, false);
}

void EpubReaderChapterSelectionActivity::drawChrome() {
  // The book title moves into the body; the header names the section.
  GUI.drawHeader(renderer, headerRect(),
                 bookInfo ? tr(STR_BOOK_INFO) : tr(STR_SELECT_CHAPTER));
}
