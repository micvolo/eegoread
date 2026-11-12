#include "activities/sudoku/SudokuInput.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
int main() {
  SudokuGame game;
  game.generate(42);
  SudokuInput input;
  int first = -1, second = -1;
  for (int i = 0; i < 81; ++i)
    if (!game.given(i)) {
      if (first < 0)
        first = i;
      else {
        second = i;
        break;
      }
    }
  input.tapCell(game, first);
  input.tapDigit(game, 3);
  assert(game.value(first) == 3 && input.digit() == 0);
  input.tapCell(game, second);
  assert(game.value(second) == 0);
  input.holdDigit(5);
  assert(input.digit() == 5);
  input.tapCell(game, first);
  input.tapCell(game, second);
  assert(game.value(first) == 5 && game.value(second) == 5);
  input.tapCell(game, second);
  assert(game.value(second) == 5);
  input.tapDigit(game, 7);
  assert(input.digit() == 7 && game.value(second) == 5);
  input.tapCell(game, second);
  assert(game.value(second) == 7);
  input.holdDigit(3);
  assert(input.digit() == 0);
  input.step(1);
  assert(input.digit() == 1);
  input.step(-1);
  assert(input.digit() == 9);
  input.clear();
  input.step(-1);
  assert(input.digit() == 9);
  game.select(first);
  game.erase();
  game.toggleNotes();
  input.tapCell(game, first);
  assert(game.notes(first) & (1u << 8));
  input.tapCell(game, first);
  assert(!(game.notes(first) & (1u << 8)));
  input.clear();
  assert(input.digit() == 0);
}
