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
  coverHeight = std::min(160, renderer.getScreenHeight() / 4);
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
  if (!continuePath.empty()) {
    card = {};
    card.action = ACTION_ROW;
    card.value = 0;
    card.title = currentBook.title.c_str();
    card.author = currentBook.author.c_str();
    card.titleText = screen.theme().bodyText;
    card.titleText.maxLines = 3;
    card.authorText = screen.theme().smallText;
    card.coverSize = {static_cast<int16_t>(coverHeight * 2 / 3), static_cast<int16_t>(coverHeight)};
    card.progressMax = 0;
    card.styles = screen.theme().listRow;
    card.coverPainterUserData = this;
    card.coverPainter = [](fui::DrawTarget&, fui::Rect rect, const fui::BookCardProps&, void* user) {
      auto* self = static_cast<HomeActivity*>(user);
      return self->coverCache.paint(rect, 0, self->coverPath);
    };
    fui::bookCard(screen.frame(), screen.takeTop(static_cast<int16_t>(coverHeight + 24)), card);
    screen.spacer(screen.theme().spaceLg);
  }
  fui::ListProps props;
  props.items = rows;
  props.count = listCount();
  props.action = ACTION_ROW;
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
