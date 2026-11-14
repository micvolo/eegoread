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
  // The open book sits on top (drawn by buildScreen); the list is the menu.
  // No file transfer entry: the SD is mounted from the Mac (./eegoread sd).
  const char* labels[MENU_COUNT] = {tr(STR_LIBRARY), tr(STR_SUDOKU), tr(STR_CHESS), tr(STR_OTHELLO)};
  for (int i = 0; i < MENU_COUNT; i++) {
    rows[i] = {};
    rows[i].label = labels[i];
    rows[i].actionValue = static_cast<int16_t>(i);
  }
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
  app.on(ACTION_BOOK, &HomeActivity::bookTrampoline, this);
}

void HomeActivity::bookTrampoline(const fui::ActionEvent&, void* user) {
  auto* self = static_cast<HomeActivity*>(user);
  if (self->continuePath.empty()) return;
  self->app.clearTapFlash();
  activityManager.goToReader(self->continuePath);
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

  // The menu is anchored to the bottom with even, generous spacing.
  props.rowGap = theme.spaceMd;
  const int menuHeight = MENU_COUNT * props.rowHeight + (MENU_COUNT - 1) * props.rowGap;

  if (!continuePath.empty()) {
    // The open book on top: cover, then full title and author, centered.
    auto& target = screen.target();
    const auto content = screen.contentRect();
    const int textWidth = std::max(1, content.width - 2 * theme.listSidePadding);
    fui::TextStyle titleStyle = theme.bodyText;
    titleStyle.align = fui::TextAlign::Center;
    titleStyle.maxLines = 4;
    fui::TextStyle authorStyle = theme.smallText;
    authorStyle.font = fui::GfxRendererTarget::FONT_LABEL;
    authorStyle.align = fui::TextAlign::Center;
    authorStyle.maxLines = 2;
    const char* title = currentBook.title.empty() ? tr(STR_CONTINUE_READING) : currentBook.title.c_str();
    const char* author = currentBook.author.empty() ? nullptr : currentBook.author.c_str();
    // Even lines read better than a long line and a lone word.
    const int16_t titleWidth = fui::balancedWrapWidth(target, title, titleStyle, static_cast<int16_t>(textWidth));
    const int16_t authorWidth =
        author ? fui::balancedWrapWidth(target, author, authorStyle, static_cast<int16_t>(textWidth)) : 0;
    const int titleHeight = fui::measureWrappedText(target, title, titleStyle, titleWidth).height;
    const int authorHeight = author ? fui::measureWrappedText(target, author, authorStyle, authorWidth).height : 0;
    const int textHeight = titleHeight + (author ? theme.spaceSm + authorHeight : 0);
    const int gap = theme.spaceMd;
    const int minMenuGap = theme.spaceLg * 2;
    const int imageHeight =
        coverPath.empty()
            ? 0
            : std::max(0, std::min<int>(coverHeight, std::min(textWidth * 3 / 2, content.height - textHeight - gap -
                                                                                     minMenuGap - menuHeight)));
    const auto book = screen.takeTop(static_cast<int16_t>(imageHeight + (imageHeight > 0 ? gap : 0) + textHeight));
    if (imageHeight > 0) {
      const fui::Rect cover{static_cast<int16_t>(book.x + (book.width - imageHeight * 2 / 3) / 2), book.y,
                            static_cast<int16_t>(imageHeight * 2 / 3), static_cast<int16_t>(imageHeight)};
      coverCache.paint(cover, 0, coverPath, true);
    }
    int16_t y = static_cast<int16_t>(book.y + imageHeight + (imageHeight > 0 ? gap : 0));
    target.text(fui::Rect{static_cast<int16_t>(book.x + (book.width - titleWidth) / 2), y, titleWidth,
                          static_cast<int16_t>(titleHeight)},
                title, titleStyle);
    if (author) {
      y = static_cast<int16_t>(y + titleHeight + theme.spaceSm);
      target.text(fui::Rect{static_cast<int16_t>(book.x + (book.width - authorWidth) / 2), y, authorWidth,
                            static_cast<int16_t>(authorHeight)},
                  author, authorStyle);
    }
    screen.frame().hit(book, ACTION_BOOK, 0, fui::InputTouch);
  }
  // Push the menu down so its last row sits on the bottom edge.
  const int slack = screen.contentRect().height - menuHeight;
  if (slack > 0) screen.spacer(static_cast<int16_t>(slack));
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}

void HomeActivity::activateIndex(int index) {
  if (index < 0 || index >= listCount()) return;
  app.clearTapFlash();
  switch (index) {
    case 0:
      activityManager.goToLibrary();
      break;
    case 1:
      activityManager.goToSudoku();
      break;
    case 2:
      activityManager.goToChess();
      break;
    default:
      activityManager.goToOthello();
      break;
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
