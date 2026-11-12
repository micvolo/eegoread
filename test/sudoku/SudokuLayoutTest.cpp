#include "activities/sudoku/SudokuLayout.h"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstdio>

int main() {
  unsigned checks = 0;
  // EEGO portrait/inverted and both landscapes, plus the C3 panel sizes.
  const freeink::ui::Rect safeAreas[] = {{8, 24, 536, 728}, {8, 16, 536, 728}, {24, 8, 728, 536}, {16, 8, 728, 536},
                                         {0, 0, 480, 800},  {0, 0, 800, 480},  {0, 0, 528, 792},  {0, 0, 792, 528}};
  for (auto safe : safeAreas) {
    for (int controls : {56, 64, 72}) {
      const int gap = 8, status = 44, header = 80;
      freeink::ui::Rect body{safe.x, static_cast<int16_t>(safe.y + header + gap), safe.width,
                             static_cast<int16_t>(safe.height - header - gap)};
      auto layout = sudokuLayout(body, controls, status, gap);
      assert(layout.grid.width == layout.grid.height && layout.grid.width % 9 == 0);
      ++checks;
      assert(layout.grid.width / 9 >= (safe.width == 536 || safe.width == 728 ? 44 : 40));
      ++checks;
      assert(layout.grid.x >= body.x && layout.grid.y >= body.y && layout.grid.right() <= body.right());
      ++checks;
      assert(layout.grid.bottom() <= body.bottom());
      ++checks;
      assert(layout.panel.width - 56 >= (layout.landscape ? 3 : 9) * 44);
      ++checks;
      assert(layout.keysY + (layout.landscape ? 3 : 1) * layout.keyHeight <= body.bottom());
      ++checks;
      for (int cell = 0; cell < 81; ++cell) {
        const int width = layout.grid.width / 9;
        const auto selection = sudokuSelectionRect(layout.grid, cell);
        assert(selection.x == layout.grid.x + cell % 9 * width);
        assert(selection.y == layout.grid.y + cell / 9 * width);
        assert(selection.right() <= layout.grid.right() && selection.bottom() <= layout.grid.bottom());
        assert(selection.width >= width && selection.height >= width);
        checks += 4;
        const int x = layout.grid.x + cell % 9 * width;
        const int y = layout.grid.y + cell / 9 * width;
        assert(sudokuCellAt(layout.grid, x, y) == cell);
        ++checks;
        assert(sudokuCellAt(layout.grid, x + width - 1, y + width - 1) == cell);
        ++checks;
      }
      assert(sudokuCellAt(layout.grid, layout.grid.right(), layout.grid.y) == -1);
      ++checks;
      assert(sudokuCellAt(layout.grid, layout.grid.x, layout.grid.bottom()) == -1);
      ++checks;
      assert(sudokuCellAt(layout.grid, layout.grid.x - 1, layout.grid.y) == -1);
      ++checks;
    }
  }
  std::printf("Sudoku layout: %u geometry/hit checks passed across 8 oriented viewports\n", checks);
}
