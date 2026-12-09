#include "HomeActivity.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalMemory.h>
#include <I18n.h>

#include "RecentBooksStore.h"
#include "activities/ActivityManager.h"
#include "components/HomeLayout.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

void HomeActivity::onEnter() {
  coverCache.invalidate();
  book = home_layout::currentBook();
  // The open book sits on top (drawn by home_layout); the list is the menu.
  // No file transfer entry: the SD is mounted from the Mac (./eegoread sd).
  const char* labels[MENU_COUNT] = {tr(STR_LIBRARY), tr(STR_SUDOKU), tr(STR_CHESS), tr(STR_OTHELLO), tr(STR_CHECKERS)};
  for (int i = 0; i < MENU_COUNT; i++) {
    rows[i] = {};
    rows[i].label = labels[i];
    rows[i].actionValue = static_cast<int16_t>(i);
  }
  if (!book.coverPath.empty()) coverCache.begin();
  UiListActivity::onEnter();
  app.on(ACTION_BOOK, &HomeActivity::bookTrampoline, this);
}

void HomeActivity::bookTrampoline(const fui::ActionEvent&, void* user) {
  auto* self = static_cast<HomeActivity*>(user);
  if (!self->book.present()) return;
  self->app.clearTapFlash();
  activityManager.goToReader(self->book.path);
}

void HomeActivity::buildScreen(UiScreen& screen) {
  const auto placed = home_layout::build(screen, renderer, book);
  if (!placed.cover.empty()) coverCache.paint(placed.cover, 0, book.coverPath, true);
  if (book.present()) screen.frame().hit(placed.block, ACTION_BOOK, 0, fui::InputTouch);

  const auto& theme = screen.theme();
  fui::ListProps props;
  props.items = rows;
  props.count = listCount();
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  props.rowHeight = home_layout::menuRowHeight(screen);
  props.rowGap = home_layout::menuRowGap(screen);
  props.rowPaddingY = 0;
  props.labelText = theme.bodyText;
  props.labelText.bold = false;
  props.labelText.align = fui::TextAlign::Left;
  props.labelText.maxLines = 1;
  props.centerSingleLine = false;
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
    case 3:
      activityManager.goToOthello();
      break;
    default:
      activityManager.goToCheckers();
      break;
  }
}

void HomeActivity::render(RenderLock&& lock) {
  coverCache.prepare();
  if (cleanInitialRefresh) {
    renderer.promoteNextRefresh(HalDisplay::HALF_REFRESH);
    cleanInitialRefresh = false;
  }
  const auto caps = renderer.grayscaleCapabilities(HalDisplay::GrayscaleMode::Absolute);
  if (book.present() && !book.coverPath.empty() && caps.supported() && caps.stripUploads) {
    const int gh = renderer.getDisplayHeight();
    const int gwBytes = renderer.getDisplayWidthBytes();
    auto plane = HalMemory::allocatePsram(static_cast<size_t>(gwBytes) * gh);
    if (plane && renderer.displayGrayscaleBase(HalDisplay::GrayscaleMode::Absolute, HalDisplay::FAST_REFRESH)) {
      for (const bool lsb : {true, false}) {
        renderer.setRenderMode(lsb ? GfxRenderer::GRAYSCALE_LSB : GfxRenderer::GRAYSCALE_MSB);
        renderer.beginStripTarget(plane.get(), 0, gh);
        renderer.clearScreen(0xFF);
        drawChrome();
        renderUi();
        drawFooter();
        renderer.endStripTarget();
        renderer.writeGrayscalePlaneStrip(lsb, plane.get(), 0, gh);
      }
      renderer.displayGrayBuffer();
      renderer.setRenderMode(GfxRenderer::BW);
      renderer.cleanupGrayscaleWithFrameBuffer();
      return;
    }
  }
  UiListActivity::render(std::move(lock));
}
