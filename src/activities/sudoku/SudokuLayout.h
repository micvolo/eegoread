#pragma once

#include <FreeInkUICore.h>

#include <algorithm>

struct SudokuLayout {
  freeink::ui::Rect grid;
  freeink::ui::Rect panel;
  bool landscape;
  int keysY;
  int toolsY;
};

inline SudokuLayout sudokuLayout(freeink::ui::Rect body, int controlHeight, int statusHeight, int gap) {
  const bool landscape = body.width > body.height;
  const int available = landscape ? std::min<int>(body.height, body.width * 2 / 3)
                                  : std::min<int>(body.width, body.height - 2 * controlHeight - statusHeight - 3 * gap);
  const int side = std::max(9, available / 9 * 9);
  const freeink::ui::Rect grid{static_cast<int16_t>(landscape ? body.x : body.x + (body.width - side) / 2), body.y,
                               static_cast<int16_t>(side), static_cast<int16_t>(side)};
  const int panelX = landscape ? grid.right() + gap : body.x;
  const int panelY = landscape ? body.y : grid.bottom() + gap;
  const freeink::ui::Rect panel{static_cast<int16_t>(panelX), static_cast<int16_t>(panelY),
                                static_cast<int16_t>(landscape ? body.right() - panelX : body.width),
                                static_cast<int16_t>(body.bottom() - panelY)};
  const int keysY = panel.y + statusHeight + gap;
  return {grid, panel, landscape, keysY, keysY + (landscape ? 3 : 1) * controlHeight + gap};
}
inline int sudokuCellAt(freeink::ui::Rect grid, int x, int y) {
  x -= grid.x;
  y -= grid.y;
  if (grid.width <= 0 || grid.height <= 0 || x < 0 || y < 0 || x >= grid.width || y >= grid.height) return -1;
  return (y * 9 / grid.height) * 9 + x * 9 / grid.width;
}
