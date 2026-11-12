#pragma once
#include <SudokuGame.h>

class SudokuInput {
 public:
  int digit() const { return selectedDigit; }
  void clear() { selectedDigit = 0; }
  void step(int delta) {
    selectedDigit = selectedDigit == 0 ? (delta > 0 ? 1 : 9) : (selectedDigit - 1 + delta + 9) % 9 + 1;
  }
  void holdDigit(int digit) { selectedDigit = selectedDigit ? 0 : digit; }
  bool tapDigit(SudokuGame& game, int digit) {
    if (selectedDigit) {
      selectedDigit = digit;
      return false;
    }
    return game.enter(digit);
  }
  bool tapCell(SudokuGame& game, int cell) {
    if (cell < 0 || cell >= 81) return false;
    bool changed = game.select(cell);
    if (selectedDigit && (game.notesMode() || game.value(cell) != selectedDigit))
      changed = game.enter(selectedDigit) || changed;
    return changed;
  }

 private:
  int selectedDigit = 0;
};
