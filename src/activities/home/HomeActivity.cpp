#include "HomeActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>

#include "RecentBooksStore.h"
#include "activities/ActivityManager.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

void HomeActivity::onEnter() {
  coverCache.invalidate();
  continuePath.clear();
  for (const auto& book : RECENT_BOOKS.getBooks()) {
    if (!RecentBooksStore::isMissing(book)) {
      currentBook = book;
      continuePath = book.path;
      break;
    }
  }
  const bool hasContinue = !continuePath.empty();
  rows[0].label = hasContinue ? (currentBook.title.empty() ? tr(STR_CONTINUE_READING) : currentBook.title.c_str())
                              : tr(STR_LIBRARY);
  rows[0].subtitle = hasContinue && !currentBook.author.empty() ? currentBook.author.c_str() : nullptr;
  rows[0].actionValue = 0;
  // The current book is its own group; the menu starts after a section gap.
  for (auto& row : rows) row.gapBefore = false;
  rows[1].gapBefore = hasContinue;
  const int libraryIndex = hasContinue ? 1 : 0;
  rows[libraryIndex].label = tr(STR_LIBRARY);
  rows[libraryIndex].actionValue = libraryIndex;
  rows[libraryIndex + 1].label = tr(STR_FILE_TRANSFER);
  rows[libraryIndex + 1].actionValue = libraryIndex + 1;
  rows[libraryIndex + 2].label = tr(STR_SUDOKU);
  rows[libraryIndex + 2].actionValue = libraryIndex + 2;
  rows[libraryIndex + 3].label = tr(STR_CHESS);
  rows[libraryIndex + 3].actionValue = libraryIndex + 3;
  rows[libraryIndex + 4].label = tr(STR_OTHELLO);
  rows[libraryIndex + 4].actionValue = libraryIndex + 4;
  coverPath.clear();
  coverHeight = HomeCoverCache::THUMB_HEIGHT;
  if (hasContinue) {
    coverPath = UITheme::getCoverThumbPath(currentBook.coverBmpPath, coverHeight);
    // Home only reads ready artwork; EPUB parsing and image conversion belong
    // to book loading. Reuse old artwork until this book is opened again.
    if (!coverPath.empty() && !Storage.exists(coverPath.c_str())) {
      coverPath = UITheme::getCoverThumbPath(currentBook.coverBmpPath, 480);
      if (!Storage.exists(coverPath.c_str())) coverPath.clear();
    }
    if (!coverPath.empty()) coverCache.begin();
  }
  UiListActivity::onEnter();
}

void HomeActivity::buildScreen(UiScreen& screen) {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(safe.y + metrics.topPadding),
                                                static_cast<int16_t>(renderer.getScreenWidth() - safe.x - safe.width),
                                                static_cast<int16_t>(renderer.getScreenHeight() - safe.y - safe.height),
                                                static_cast<int16_t>(safe.x)});
  fui::ListProps props;
  props.items = rows;
  props.count = listCount();
  props.action = ACTION_ROW;
  const auto& theme = screen.theme();
  const int touchHeight = screen.device().hasTouch
                              ? std::max<int>(theme.minTouchSize, screen.device().minTouchSize)
                              : theme.listMinRowHeight;
  props.rowHeight = static_cast<int16_t>(std::max<int>(
      screen.target().lineHeight(theme.bodyText.font), touchHeight));
  props.rowGap = 0;
  props.rowPaddingY = 0;
  props.sectionGap = static_cast<int16_t>(theme.spaceLg * 3 / 2);
  props.labelText = theme.bodyText;
  props.labelText.bold = false;
  props.labelText.align = fui::TextAlign::Left;
  props.labelText.maxLines = 1;
  props.subtitleText = theme.smallText;
  props.subtitleText.font = fui::GfxRendererTarget::FONT_LABEL;
  props.subtitleText.bold = false;
  props.subtitleText.align = fui::TextAlign::Left;
  props.subtitleText.maxLines = 1;
  props.centerSingleLine = false;
  if (!coverPath.empty()) {
    const auto content = screen.contentRect();
    const int bookHeight = screen.target().lineHeight(props.labelText.font) +
                           (rows[0].subtitle ? screen.target().lineHeight(props.subtitleText.font) : 0);
    const int menuHeight =
        props.count * props.rowHeight + std::max(0, bookHeight - props.rowHeight) + props.sectionGap;
    const int gap = theme.spaceSm;
    const int imageHeight =
        std::max(0, std::min<int>(coverHeight, std::min(std::max(0, content.width - 2 * theme.listSidePadding) * 3 / 2,
                                                        content.height - menuHeight - gap)));
    const auto artwork = screen.takeTop(static_cast<int16_t>(imageHeight));
    const fui::Rect cover{static_cast<int16_t>(artwork.x + (artwork.width - imageHeight * 2 / 3) / 2), artwork.y,
                          static_cast<int16_t>(imageHeight * 2 / 3), static_cast<int16_t>(imageHeight)};
    if (imageHeight > 0) {
      // Title and author already appear in the row below, even if artwork fails.
      coverCache.paint(cover, 0, coverPath, true);
    }
    screen.frame().hit(artwork, ACTION_ROW, 0, fui::InputTouch);
    screen.spacer(theme.spaceSm);
  }
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}

void HomeActivity::activateIndex(int index) {
  if (index < 0 || index >= listCount()) return;
  app.clearTapFlash();
  if (!continuePath.empty() && index == 0) {
    activityManager.goToReader(continuePath);
  } else if (index == (continuePath.empty() ? 0 : 1)) {
    activityManager.goToLibrary();
  } else if (index == (continuePath.empty() ? 1 : 2)) {
    activityManager.goToUsbDrive();
  } else if (index == (continuePath.empty() ? 2 : 3)) {
    activityManager.goToSudoku();
  } else if (index == (continuePath.empty() ? 3 : 4)) {
    activityManager.goToChess();
  } else {
    activityManager.goToOthello();
  }
}

void HomeActivity::render(RenderLock&& lock) {
  coverCache.prepare();
  if (cleanInitialRefresh) {
    renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
    cleanInitialRefresh = false;
  }
  UiListActivity::render(std::move(lock));
}
