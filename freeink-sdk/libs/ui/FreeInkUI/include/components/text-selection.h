#pragma once
#include "../FreeInkUICore.h"

namespace freeink {
namespace ui {
// The only two selection marks. See docs/brand-manual.md before changing them.
// Focus: an em dash before the label. Active choice: bold label plus underline.
constexpr int16_t EM_DASH_WIDTH = 16;
constexpr int16_t EM_DASH_THICKNESS = 2;
constexpr int16_t EM_DASH_GAP = 8;  // dash end to label start; closer reads as a minus sign
constexpr int16_t EM_DASH_ADVANCE = EM_DASH_WIDTH + EM_DASH_GAP;
constexpr int16_t UNDERLINE_THICKNESS = 2;
constexpr int16_t UNDERLINE_RISE = 3;  // underline top above the text block bottom

inline void drawEmDash(DrawTarget& target, int x, int centerY, Paint paint = Paint::solid(Color::Black)) {
  target.fill(Rect{static_cast<int16_t>(x), static_cast<int16_t>(centerY - EM_DASH_THICKNESS / 2), EM_DASH_WIDTH,
                   EM_DASH_THICKNESS},
              paint);
}
// Dash placed EM_DASH_GAP before a label starting at labelX.
inline void drawEmDashBefore(DrawTarget& target, int labelX, int centerY, Paint paint = Paint::solid(Color::Black)) {
  drawEmDash(target, labelX - EM_DASH_ADVANCE, centerY, paint);
}
inline void drawTextUnderline(DrawTarget& target, Rect rect, const char* text, TextStyle style) {
  if (!text || rect.empty()) return;
  const auto measured = measureWrappedText(target, text, style, rect.width);
  const int width = clampI16(measured.width, 0, rect.width);
  int x = rect.x;
  if (style.align == TextAlign::Center)
    x += (rect.width - width) / 2;
  else if (style.align == TextAlign::Right)
    x += rect.width - width;
  // Leading spaces may encode hierarchy (for example EPUB subchapters).
  // Keep their text advance, but don't underline the empty indentation.
  int leadingSpaces = 0;
  while (text[leadingSpaces] == ' ') ++leadingSpaces;
  const int indent = leadingSpaces > 0
                         ? clampI16(leadingSpaces * target.measureText(style.font, " ", style).width, 0, width)
                         : 0;
  const int y = clampI16(rect.y + (rect.height - measured.height) / 2 + measured.height - UNDERLINE_RISE, rect.y,
                         rect.bottom() - UNDERLINE_THICKNESS);
  target.fill(Rect{static_cast<int16_t>(x + indent), static_cast<int16_t>(y), static_cast<int16_t>(width - indent),
                   UNDERLINE_THICKNESS},
              Paint::solid(Color::Black));
}
}  // namespace ui
}  // namespace freeink
