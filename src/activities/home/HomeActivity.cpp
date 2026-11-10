#include "HomeActivity.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>
#include <Memory.h>

#include "RecentBooksStore.h"
#include "activities/ActivityManager.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

void HomeActivity::onEnter() {
  continuePath.clear();
  for (const auto& book : RECENT_BOOKS.getBooks()) {
    if (!RecentBooksStore::isMissing(book)) {
      currentBook = book;
      continuePath = book.path;
      break;
    }
  }
  const bool hasContinue = !continuePath.empty();
  rows[0].label = hasContinue ? tr(STR_CONTINUE_READING) : tr(STR_LIBRARY);
  rows[0].actionValue = 0;
  const int libraryIndex = hasContinue ? 1 : 0;
  rows[libraryIndex].label = tr(STR_LIBRARY);
  rows[libraryIndex].actionValue = libraryIndex;
  rows[libraryIndex + 1].label = tr(STR_FILE_TRANSFER);
  rows[libraryIndex + 1].actionValue = libraryIndex + 1;
  coverPath.clear();
  coverHeight = std::min(320, renderer.getScreenHeight() / 2);
  if (hasContinue) {
    coverPath = UITheme::getCoverThumbPath(currentBook.coverBmpPath, coverHeight);
    if (!Storage.exists(coverPath.c_str()) && FsHelpers::hasReflowableBookExtension(continuePath)) {
      auto epub = makeUniqueNoThrow<Epub>(continuePath, "/.crosspoint");
      if (epub && epub->generateThumbBmpFromSource(coverHeight)) coverPath = epub->getThumbBmpPath(coverHeight);
    }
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
  const int padding = screen.device().hasTouch ? theme.listTouchRowPaddingY : theme.listRowPaddingY;
  props.rowHeight = static_cast<int16_t>(std::max<int>(
      theme.listMinRowHeight, screen.target().lineHeight(theme.bodyText.font) + 2 * std::max(0, padding)));
  props.rowGap = theme.listRowGap;
  if (screen.device().hasTouch) {
    props.rowHeight = static_cast<int16_t>(std::max<int>(
        props.rowHeight,
        std::max<int>(theme.listTouchMinRowHeight, std::max<int>(screen.device().minTouchSize, theme.minTouchSize))));
    props.rowGap = std::max(theme.listRowGap, theme.listTouchRowGap);
  }
  if (!continuePath.empty()) {
    auto titleStyle = theme.bodyText;
    titleStyle.bold = true;
    titleStyle.align = fui::TextAlign::Center;
    titleStyle.maxLines = 2;
    auto authorStyle = theme.smallText;
    authorStyle.bold = false;
    authorStyle.align = fui::TextAlign::Center;
    authorStyle.maxLines = 1;
    const auto content = screen.contentRect();
    const int textWidth = std::max(1, content.width - 2 * theme.spaceLg);
    const int titleHeight =
        fui::measureWrappedText(screen.target(), currentBook.title.c_str(), titleStyle, textWidth).height;
    const int authorHeight = currentBook.author.empty() ? 0 : screen.target().lineHeight(authorStyle.font);
    const int menuHeight = props.count * props.rowHeight + (props.count - 1) * props.rowGap;
    const int gap = theme.spaceMd;
    const int imageHeight =
        std::max(0, std::min<int>(coverHeight, std::min(textWidth * 3 / 2, content.height - menuHeight - titleHeight -
                                                                               authorHeight - 4 * gap)));
    const auto artwork = screen.takeTop(static_cast<int16_t>(imageHeight));
    const fui::Rect cover{static_cast<int16_t>(artwork.x + (artwork.width - imageHeight * 2 / 3) / 2), artwork.y,
                          static_cast<int16_t>(imageHeight * 2 / 3), static_cast<int16_t>(imageHeight)};
    if (imageHeight > 0) coverCache.paint(cover, 0, coverPath, true);
    screen.spacer(gap);
    const auto titleBand = screen.takeTop(static_cast<int16_t>(titleHeight));
    screen.target().text(fui::Rect{static_cast<int16_t>(titleBand.x + theme.spaceLg), titleBand.y,
                                   static_cast<int16_t>(textWidth), titleBand.height},
                         currentBook.title.c_str(), titleStyle);
    if (authorHeight > 0) {
      screen.spacer(gap);
      const auto authorBand = screen.takeTop(static_cast<int16_t>(authorHeight));
      screen.target().text(fui::Rect{static_cast<int16_t>(authorBand.x + theme.spaceLg), authorBand.y,
                                     static_cast<int16_t>(textWidth), authorBand.height},
                           currentBook.author.c_str(), authorStyle);
    }
    screen.spacer(2 * gap);
    const int heroHeight = screen.contentRect().y - content.y;
    screen.frame().hit(fui::Rect{content.x, content.y, content.width, static_cast<int16_t>(heroHeight)}, ACTION_ROW, 0,
                       fui::InputTouch);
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
  } else {
    activityManager.goToUsbDrive();
  }
}

void HomeActivity::render(RenderLock&& lock) {
  if (cleanInitialRefresh) {
    renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
    cleanInitialRefresh = false;
  }
  UiListActivity::render(std::move(lock));
}
