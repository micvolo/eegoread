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

  // Book information rows sit above the chapters and are never selectable.
  infoCount = 0;
  if (bookInfo) {
    // The title is the header; the rows start with the author.
    if (!epub->getAuthor().empty()) infoLabels[infoCount++] = epub->getAuthor();
    char summary[128];
    snprintf(summary, sizeof(summary), tr(STR_BOOK_PROGRESS_PERCENT), bookInfo->progressPercent);
    infoLabels[infoCount++] = summary;
    if (bookInfo->chapterPages > 0) {
      snprintf(summary, sizeof(summary), tr(STR_CHAPTER_PAGE_POSITION), bookInfo->currentPage, bookInfo->chapterPages);
      infoLabels[infoCount++] = summary;
    }
    if (bookInfo->estimatedBookPages > 0) {
      snprintf(summary, sizeof(summary), tr(STR_BOOK_ESTIMATED_PAGES), bookInfo->estimatedBookPages);
      infoLabels[infoCount++] = summary;
    }
  }
  nav.selected = infoCount + currentTocIndex;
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
    if (index < infoCount) {
      windowLabels[i] = infoLabels[index];
      item.enabled = false;
    } else {
      const auto tocItem = epub->getTocItem(index - infoCount);
      std::string indent(tocItem.level > 0 ? (tocItem.level - 1) * 2 : 0, ' ');
      windowLabels[i] = indent + tocItem.title;
      item.gapBefore = index == infoCount && infoCount > 0;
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
  if (index < infoCount || index >= listCount()) {
    return;
  }
  // The activated row leaves this screen (finish); a lingering flash would gray
  // an unrelated element on the next render.
  app.clearTapFlash();
  nav.selected = index;
  const auto tocItem = epub->getTocItem(index - infoCount);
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

void EpubReaderChapterSelectionActivity::navigateButtons() {
  // Walk only the chapter rows; information rows above them stay inert.
  const int chapters = listCount() - infoCount;
  if (chapters <= 0) return;
  const auto chapter = [this] { return activeNav().selected - infoCount; };
  buttonNavigator.onNextPress(
      [this, chapters, chapter] { moveSelectionTo(infoCount + ButtonNavigator::nextIndex(chapter(), chapters)); });
  buttonNavigator.onPreviousPress(
      [this, chapters, chapter] { moveSelectionTo(infoCount + ButtonNavigator::previousIndex(chapter(), chapters)); });
  buttonNavigator.onNextContinuous([this, chapters, chapter] {
    moveSelectionTo(infoCount + ButtonNavigator::nextPageIndex(chapter(), chapters, activeNav().inputPageRows()));
  });
  buttonNavigator.onPreviousContinuous([this, chapters, chapter] {
    moveSelectionTo(infoCount + ButtonNavigator::previousPageIndex(chapter(), chapters, activeNav().inputPageRows()));
  });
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

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateIndex(nav.selected);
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
  // Book facts and chapters are separate groups: a double section gap.
  props.sectionGap = static_cast<int16_t>(screen.theme().spaceLg * 2);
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
  // The book's own title names this screen.
  const char* title = epub && !epub->getTitle().empty() ? epub->getTitle().c_str() : tr(STR_SELECT_CHAPTER);
  GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer, true, false), title);
}
