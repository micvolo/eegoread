#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// Random Sudoku isomorphisms preserve each template's solution and logical difficulty.
class SudokuGame {
 public:
  enum class Difficulty : uint8_t { Easy, Medium, Hard, Expert };
  static constexpr size_t CELL_COUNT = 81;
  static constexpr size_t SAVE_BYTES = 260;
  void generate(uint32_t seed, Difficulty difficulty = Difficulty::Expert);
  Difficulty difficulty() const { return difficulty_; }
  bool select(int cell);
  bool enter(int digit);
  bool erase();
  void toggleNotes() { notesMode_ = !notesMode_; }
  bool notesMode() const { return notesMode_; }
  uint8_t selected() const { return selected_; }
  uint8_t value(int cell) const { return cell >= 0 && cell < 81 ? values_[cell] : 0; }
  uint8_t given(int cell) const { return cell >= 0 && cell < 81 ? givens_[cell] : 0; }
  uint16_t notes(int cell) const { return cell >= 0 && cell < 81 ? notes_[cell] : 0; }
  bool conflicts(int cell) const;
  bool complete() const;
  void encode(std::array<uint8_t, SAVE_BYTES>& record, uint32_t revision = 0) const;
  // Failure leaves the game unspecified; the caller starts a new game.
  bool decode(const std::array<uint8_t, SAVE_BYTES>& record, uint32_t* revision = nullptr);
  uint32_t seed() const { return seed_; }

 private:
  std::array<uint8_t, CELL_COUNT> givens_{};
  std::array<uint8_t, CELL_COUNT> solution_{};
  std::array<uint8_t, CELL_COUNT> values_{};
  std::array<uint16_t, CELL_COUNT> notes_{};
  uint32_t seed_ = 0;
  Difficulty difficulty_ = Difficulty::Expert;
  uint8_t selected_ = 0;
  bool notesMode_ = false;
};
