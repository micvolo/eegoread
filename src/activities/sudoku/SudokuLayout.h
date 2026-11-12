#pragma once

#include <FreeInkUICore.h>

#include <algorithm>

struct SudokuLayout {
  freeink::ui::Rect grid;
  freeink::ui::Rect panel;
  bool landscape;
  int keysY;
  int keyHeight;
};

// Portrait: the grid takes the full body width (like the Chess board, with
// the same 2 px allowance for its frame) and starts at the body top, so both
// games put their board in the same place. Status and keys fill the rest;
// the keys share the grid's edges so each digit sits under its column.
inline SudokuLayout sudokuLayout(freeink::ui::Rect body, int controlHeight, int statusHeight, int gap) {
  const bool landscape = body.width > body.height;
  if (landscape) {
    const int side = std::max(9, std::min<int>(body.height, body.width * 2 / 3) / 9 * 9);
    const freeink::ui::Rect grid{body.x, static_cast<int16_t>(body.y + (body.height - side) / 2),
                                 static_cast<int16_t>(side), static_cast<int16_t>(side)};
    const int panelX = grid.right() + gap;
    const freeink::ui::Rect panel{static_cast<int16_t>(panelX), grid.y, static_cast<int16_t>(body.right() - panelX),
                                  grid.height};
    const int keysY = panel.y + statusHeight + gap;
    const int keyHeight = std::max(controlHeight, std::min(88, (panel.bottom() - keysY) / 3));
    return {grid, panel, landscape, keysY, keyHeight};
  }
  constexpr int FRAME = 2;  // matches the Chess board frame
  constexpr int MIN_KEY = 40;
  const int below = gap + statusHeight + gap + MIN_KEY;
  const int side = std::max(9, std::min<int>(body.width - 2 * FRAME, body.height - below) / 9 * 9);
  const freeink::ui::Rect grid{static_cast<int16_t>(body.x + (body.width - side) / 2), body.y,
                               static_cast<int16_t>(side), static_cast<int16_t>(side)};
  const freeink::ui::Rect panel{grid.x, static_cast<int16_t>(grid.bottom() + gap), grid.width,
                                static_cast<int16_t>(body.bottom() - grid.bottom() - gap)};
  const int keysY = panel.y + statusHeight + gap;
  const int keyHeight = std::max(0, std::min(controlHeight, body.bottom() - keysY));
  return {grid, panel, landscape, keysY, keyHeight};
}
inline int sudokuCellAt(freeink::ui::Rect grid, int x, int y) {
  x -= grid.x;
  y -= grid.y;
  if (grid.width <= 0 || grid.height <= 0 || x < 0 || y < 0 || x >= grid.width || y >= grid.height) return -1;
  return (y * 9 / grid.height) * 9 + x * 9 / grid.width;
}

inline freeink::ui::Rect sudokuSelectionRect(freeink::ui::Rect grid, int selected) {
  const int cell = grid.width / 9;
  const int x = grid.x + selected % 9 * cell;
  const int y = grid.y + selected / 9 * cell;
  return {static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(std::min(cell + 1, grid.right() - x)),
          static_cast<int16_t>(std::min(cell + 1, grid.bottom() - y))};
}
