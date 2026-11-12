#pragma once

// Tap rect of the back button BaseTheme::drawHeader paints on touch boards.
// The header's FreeInkUI frame is non-interactive, so the rect is recorded
// here at draw time and consumed by MappedInputManager's Back mapping; every
// screen that draws a titled header gets tap-to-go-back without its own
// routing. Cleared on activity exit (and by headerless draws) so a stale rect
// never eats taps on a new screen. Written by the render task and read by the
// loop task; a torn int read at worst misroutes one tap on a band that is
// being redrawn, so no lock is taken.
namespace HeaderBackTapTarget {
inline int x = 0;
inline int y = 0;
inline int w = 0;
inline int h = 0;

inline void set(const int newX, const int newY, const int newW, const int newH) {
  x = newX;
  y = newY;
  w = newW;
  h = newH;
}

inline void clear() { w = 0; }

// The title beside the arrow goes back too: one band from the arrow through
// the title text, capped at half the header so right-side actions stay free.
inline void setWithTitle(const int arrowX, const int arrowY, const int arrowSize, const int titleWidth,
                         const int bandWidth) {
  constexpr int TITLE_GAP = 16;  // arrow-to-title spacing plus a little slack
  const int width = arrowSize + (titleWidth > 0 ? TITLE_GAP + titleWidth : 0);
  set(arrowX, arrowY, width < bandWidth / 2 ? width : (bandWidth / 2 > arrowSize ? bandWidth / 2 : arrowSize),
      arrowSize);
}

inline bool containsUnpadded(const int tx, const int ty) {
  return w > 0 && tx >= x && tx < x + w && ty >= y && ty < y + h;
}

inline bool contains(const int tx, const int ty) {
  // Keep near-miss Back taps out of the adjacent control-center tap band.
  constexpr int TOUCH_PADDING = 12;
  return w > 0 && tx >= x - TOUCH_PADDING && tx < x + w + TOUCH_PADDING && ty >= y - TOUCH_PADDING &&
         ty < y + h + TOUCH_PADDING;
}
}  // namespace HeaderBackTapTarget
