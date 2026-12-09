#pragma once

#include <string>

#include "RecentBooksStore.h"
#include "components/UiAppHost.h"

class GfxRenderer;

// The Home screen's geometry, shared with the sleep screen so the book's title
// and author sit on exactly the same pixels in both: the open book on top
// (cover, then full centered title and author), the menu anchored below.
namespace home_layout {

constexpr int MENU_COUNT = 5;

// The book Home shows: the most recent one still on the card.
struct Book {
  std::string path;
  RecentBook info;
  std::string coverPath;  // ready thumbnail, empty when there is none
  int coverHeight = 0;
  bool present() const { return !path.empty(); }
};
Book currentBook();

struct Placed {
  freeink::ui::Rect block;  // cover + text, the book's tap target
  freeink::ui::Rect cover;  // empty when the book has no cover
};

// Sets the content margin, then lays out and draws the title and author.
// The cover area is only reserved (the caller paints it, or leaves it blank);
// on return the content rect is exactly the menu band at the bottom.
Placed build(UiAppHost::UiScreen& screen, const GfxRenderer& renderer, const Book& book);

// Height and spacing of the menu rows below the book.
int16_t menuRowHeight(UiAppHost::UiScreen& screen);
int16_t menuRowGap(UiAppHost::UiScreen& screen);

}  // namespace home_layout
