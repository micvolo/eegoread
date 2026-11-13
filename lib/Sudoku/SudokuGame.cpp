#include "SudokuGame.h"

#include <algorithm>

namespace {
// Nested clues from Inkala's two "hardest" grids. Difficulty is certified by
// logical techniques, not clue count: easy = naked singles; medium = hidden
// singles; hard = Inkala's originals, beyond any simple technique.
// Keep the hard templates and the randomization order stable for saves.
constexpr char PUZZLES[][2][82] = {
    {"100007090030020078009600520005310906010080002600004000300000010240000007097200350",
     "800000000003680000070090200050007000000045700080100030001000068438520010090308450"},
    {"100807090030020008009600500405300980013086002600704005300000019040000807007000300",
     "800000009003600070070090200050007096000045720000100030021000068008500010090000400"},
    {"100007090030020008009600500005300900010080002600004000300000010040000007007000300",
     "800000000003600000070090200050007000000045700000100030001000068008500010090000400"}};
constexpr char SOLUTIONS[][82] = {"162857493534129678789643521475312986913586742628794135356478219241935867897261354",
                                  "812753649943682175675491283154237896369845721287169534521974368438526917796318452"};
uint32_t next(uint32_t& state) {
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}
void shuffle(uint8_t* values, int count, uint32_t& state) {
  for (int i = count - 1; i > 0; --i) std::swap(values[i], values[next(state) % (i + 1)]);
}
void axis(uint8_t* values, uint32_t& state) {
  uint8_t groups[] = {0, 1, 2};
  shuffle(groups, 3, state);
  for (int group = 0; group < 3; ++group) {
    uint8_t within[] = {0, 1, 2};
    shuffle(within, 3, state);
    for (int i = 0; i < 3; ++i) values[group * 3 + i] = groups[group] * 3 + within[i];
  }
}
uint32_t checksum(const uint8_t* bytes, size_t count) {
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < count; ++i) hash = (hash ^ bytes[i]) * 16777619u;
  return hash;
}
void put32(uint8_t* out, uint32_t value) {
  for (int i = 0; i < 4; ++i) out[i] = static_cast<uint8_t>(value >> (i * 8));
}
uint32_t get32(const uint8_t* in) {
  uint32_t value = 0;
  for (int i = 0; i < 4; ++i) value |= static_cast<uint32_t>(in[i]) << (i * 8);
  return value;
}
}  // namespace

// Generation order and templates are part of the save format.
void SudokuGame::generate(const uint32_t seed, const Difficulty difficulty) {
  seed_ = seed;
  difficulty_ = static_cast<uint8_t>(difficulty) <= static_cast<uint8_t>(Difficulty::Hard) ? difficulty : Difficulty::Hard;
  uint32_t rng = seed ? seed : 0x9e3779b9u;
  const int source = next(rng) % 2;
  uint8_t digits[] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  uint8_t rows[9], columns[9];
  shuffle(digits, 9, rng);
  axis(rows, rng);
  axis(columns, rng);
  const bool transpose = (next(rng) & 1) != 0;
  for (int i = 0; i < 81; ++i) {
    const int row = rows[i / 9], col = columns[i % 9];
    const int from = transpose ? col * 9 + row : row * 9 + col;
    const int given = PUZZLES[static_cast<uint8_t>(difficulty_)][source][from] - '0';
    givens_[i] = given ? digits[given - 1] : 0;
    solution_[i] = digits[SOLUTIONS[source][from] - '1'];
  }
  values_ = givens_;
  notes_.fill(0);
  notesMode_ = false;
  selected_ = 0;
  while (selected_ < 80 && givens_[selected_]) ++selected_;
}
bool SudokuGame::select(const int cell) {
  if (cell < 0 || cell >= 81) return false;
  selected_ = static_cast<uint8_t>(cell);
  return true;
}
bool SudokuGame::enter(const int digit) {
  if (digit < 1 || digit > 9 || givens_[selected_]) return false;
  if (notesMode_) {
    if (values_[selected_]) return false;
    notes_[selected_] ^= static_cast<uint16_t>(1u << (digit - 1));
  } else {
    values_[selected_] = values_[selected_] == digit ? 0 : digit;
    notes_[selected_] = 0;
  }
  return true;
}
bool SudokuGame::erase() {
  if (givens_[selected_] || (!values_[selected_] && !notes_[selected_])) return false;
  values_[selected_] = 0;
  notes_[selected_] = 0;
  return true;
}
bool SudokuGame::conflicts(const int cell) const {
  if (cell < 0 || cell >= 81 || !values_[cell]) return false;
  const int r = cell / 9, c = cell % 9;
  for (int i = 0; i < 81; ++i) {
    if (i != cell && values_[i] == values_[cell] &&
        (i / 9 == r || i % 9 == c || (i / 27 == r / 3 && (i % 9) / 3 == c / 3)))
      return true;
  }
  return false;
}
bool SudokuGame::complete() const { return values_ == solution_; }

void SudokuGame::encode(std::array<uint8_t, SAVE_BYTES>& record, const uint32_t revision) const {
  record.fill(0);
  record[0] = 'S';
  record[1] = 'D';
  record[2] = 3;
  put32(record.data() + 3, seed_);
  for (int i = 0; i < 81; ++i) {
    record[7 + i] = values_[i];
    record[88 + i * 2] = static_cast<uint8_t>(notes_[i]);
    record[89 + i * 2] = static_cast<uint8_t>(notes_[i] >> 8);
  }
  record[250] = selected_;
  record[251] = (static_cast<uint8_t>(difficulty_) << 1) | (notesMode_ ? 1 : 0);
  put32(record.data() + 252, revision);
  put32(record.data() + 256, checksum(record.data(), 256));
}
bool SudokuGame::decode(const std::array<uint8_t, SAVE_BYTES>& record, uint32_t* revision) {
  if (record[0] != 'S' || record[1] != 'D' || record[2] < 1 || record[2] > 3 || record[250] >= 81 ||
      record[251] > (record[2] == 1 ? 1 : record[2] == 2 ? 7 : 5) ||
      get32(record.data() + 256) != checksum(record.data(), 256))
    return false;
  // Version 1 was expert only; version 2 had four levels (its "hard" grids are gone, expert is now hard).
  const int level = record[2] == 1 ? 3 : record[251] >> 1;
  if (record[2] == 2 && level == 2) return false;
  generate(get32(record.data() + 3),
           record[2] == 3 ? static_cast<Difficulty>(level) : static_cast<Difficulty>(level == 3 ? 2 : level));
  for (int i = 0; i < 81; ++i) {
    const uint8_t value = record[7 + i];
    const uint16_t notes = record[88 + i * 2] | (static_cast<uint16_t>(record[89 + i * 2]) << 8);
    if (value > 9 || notes > 511 || (givens_[i] && value != givens_[i]) || (value && notes)) return false;
    values_[i] = value;
    notes_[i] = notes;
  }
  selected_ = record[250];
  notesMode_ = (record[251] & 1) != 0;
  if (revision) *revision = get32(record.data() + 252);
  return true;
}
