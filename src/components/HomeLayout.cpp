#include "HomeLayout.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <memory>
#include <new>

#include "components/HomeCoverCache.h"
#include "components/HomeTitleScreen.h"
#include "components/UITheme.h"

namespace fui = freeink::ui;

namespace home_layout {

Book currentBook() {
  Book book;
  for (const auto& recent : RECENT_BOOKS.getBooks()) {
    if (!RecentBooksStore::isMissing(recent)) {
      book.info = recent;
      book.path = recent.path;
      break;
    }
  }
  if (!book.present()) return book;
  book.coverHeight = HomeCoverCache::THUMB_HEIGHT;
  book.coverPath = UITheme::getCoverThumbPath(book.info.coverBmpPath, book.coverHeight);
  // Prefer the 4-gray thumbnail even when recent.json still holds an older
  // thumb_[HEIGHT].bmp path; fall back to the existing file until the book is reopened.
  if (!book.coverPath.empty()) {
    const size_t legacyPos = book.coverPath.rfind("/thumb_");
    if (legacyPos != std::string::npos) {
      std::string grayPath = book.coverPath;
      grayPath.replace(legacyPos, 7, "/thumb4g_");
      if (Storage.exists(grayPath.c_str())) book.coverPath = std::move(grayPath);
    }
  }
  if (!book.coverPath.empty() && !Storage.exists(book.coverPath.c_str())) {
    const size_t grayPos = book.coverPath.rfind("/thumb4g_");
    if (grayPos != std::string::npos) {
      std::string legacyPath = book.coverPath;
      legacyPath.replace(grayPos, 9, "/thumb_");
      if (Storage.exists(legacyPath.c_str())) book.coverPath = std::move(legacyPath);
    }
  }
  if (!book.coverPath.empty() && !Storage.exists(book.coverPath.c_str())) {
    book.coverPath.clear();
  }
  return book;
}

int16_t menuRowHeight(UiAppHost::UiScreen& screen) {
  const auto& theme = screen.theme();
  const int touchHeight = screen.device().hasTouch ? std::max<int>(theme.minTouchSize, screen.device().minTouchSize)
                                                   : theme.listMinRowHeight;
  return static_cast<int16_t>(std::max<int>(screen.target().lineHeight(theme.bodyText.font), touchHeight));
}

// Rows sit close (the touch row height already gives them air); the menu as a
// whole gets generous padding from the book above and the panel edge below,
// so a longer list still reads as one compact block.
int16_t menuRowGap(UiAppHost::UiScreen&) { return 0; }

Placed build(UiAppHost::UiScreen& screen, const GfxRenderer& renderer, const Book& book) {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, false, false);
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(safe.y + metrics.topPadding),
                                                static_cast<int16_t>(renderer.getScreenWidth() - safe.x - safe.width),
                                                static_cast<int16_t>(renderer.getScreenHeight() - safe.y - safe.height),
                                                static_cast<int16_t>(safe.x)});
  const auto& theme = screen.theme();
  screen.spacer(static_cast<int16_t>(theme.spaceLg * 2), fui::LayoutAnchor::Bottom);
  const int menuHeight = MENU_COUNT * menuRowHeight(screen) + (MENU_COUNT - 1) * menuRowGap(screen);

  Placed placed;
  if (book.present()) {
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
    const char* title = book.info.title.empty() ? tr(STR_CONTINUE_READING) : book.info.title.c_str();
    const char* author = book.info.author.empty() ? nullptr : book.info.author.c_str();
    // Even lines read better than a long line and a lone word.
    const int16_t titleWidth = fui::balancedWrapWidth(target, title, titleStyle, static_cast<int16_t>(textWidth));
    const int16_t authorWidth =
        author ? fui::balancedWrapWidth(target, author, authorStyle, static_cast<int16_t>(textWidth)) : 0;
    const int titleHeight = fui::measureWrappedText(target, title, titleStyle, titleWidth).height;
    const int authorHeight = author ? fui::measureWrappedText(target, author, authorStyle, authorWidth).height : 0;
    const int textHeight = titleHeight + (author ? theme.spaceSm + authorHeight : 0);
    const int gap = theme.spaceMd;
    const int minMenuGap = theme.spaceLg * 3;
    const int imageHeight =
        book.coverPath.empty()
            ? 0
            : std::max(0, std::min<int>(book.coverHeight,
                                        std::min(textWidth * 3 / 2,
                                                 content.height - textHeight - gap - minMenuGap - menuHeight)));
    placed.block = screen.takeTop(static_cast<int16_t>(imageHeight + (imageHeight > 0 ? gap : 0) + textHeight));
    if (imageHeight > 0) {
      placed.cover = fui::Rect{static_cast<int16_t>(placed.block.x + (placed.block.width - imageHeight * 2 / 3) / 2),
                               placed.block.y, static_cast<int16_t>(imageHeight * 2 / 3),
                               static_cast<int16_t>(imageHeight)};
    }
    int16_t y = static_cast<int16_t>(placed.block.y + imageHeight + (imageHeight > 0 ? gap : 0));
    target.text(fui::Rect{static_cast<int16_t>(placed.block.x + (placed.block.width - titleWidth) / 2), y,
                          titleWidth, static_cast<int16_t>(titleHeight)},
                title, titleStyle);
    if (author) {
      y = static_cast<int16_t>(y + titleHeight + theme.spaceSm);
      target.text(fui::Rect{static_cast<int16_t>(placed.block.x + (placed.block.width - authorWidth) / 2), y,
                            authorWidth, static_cast<int16_t>(authorHeight)},
                  author, authorStyle);
    }
  }
  // Push the menu down so its last row sits on the bottom edge.
  const int slack = screen.contentRect().height - menuHeight;
  if (slack > 0) screen.spacer(static_cast<int16_t>(slack));
  return placed;
}

}  // namespace home_layout

bool drawHomeTitleScreen(GfxRenderer& renderer) {
  struct Ctx {
    const GfxRenderer* renderer;
    home_layout::Book book;
  } ctx{&renderer, home_layout::currentBook()};
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);
  renderer.clearScreen();
  if (!ctx.book.present()) return true;
  // Same component, fonts and margins as Home; only the text is drawn.
  std::unique_ptr<UiAppHost> host(new (std::nothrow) UiAppHost(renderer));
  if (!host) return false;
  host->resetUi();
  host->app.setScreen(
      [](UiAppHost::UiScreen& screen, void* user) {
        const auto* c = static_cast<const Ctx*>(user);
        home_layout::build(screen, *c->renderer, c->book);
      },
      &ctx);
  host->renderUi();
  return true;
}
