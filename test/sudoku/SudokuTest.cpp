#include <SudokuGame.h>
#include <SudokuSaveSlots.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

namespace {
unsigned checks = 0;
#define CHECK(x)                                           \
  do {                                                     \
    ++checks;                                              \
    if (!(x)) {                                            \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #x); \
      std::exit(1);                                        \
    }                                                      \
  } while (false)
uint16_t candidates(const std::array<uint8_t, 81>& board, int cell) {
  uint16_t mask = 0x1ff;
  int r = cell / 9, c = cell % 9;
  for (int i = 0; i < 81; ++i) {
    if (board[i] && (i / 9 == r || i % 9 == c || (i / 27 == r / 3 && (i % 9) / 3 == c / 3))) {
      mask &= static_cast<uint16_t>(~(1u << (board[i] - 1)));
    }
  }
  return mask;
}
struct Solver {
  std::array<uint8_t, 81> board{}, solution{};
  unsigned nodes = 0;
  int solutions = 0;
  void search() {
    CHECK(++nodes < 2000000);
    int cell = -1, best = 10;
    uint16_t choices = 0;
    for (int i = 0; i < 81; ++i) {
      if (board[i]) continue;
      uint16_t mask = candidates(board, i);
      const int count = __builtin_popcount(mask);
      if (!count) return;
      if (count < best) {
        cell = i;
        best = count;
        choices = mask;
      }
    }
    if (cell < 0) {
      if (++solutions == 1) solution = board;
      return;
    }
    for (int digit = 1; digit <= 9 && solutions < 2; ++digit) {
      if (!(choices & (1u << (digit - 1)))) continue;
      board[cell] = static_cast<uint8_t>(digit);
      search();
    }
    board[cell] = 0;
  }
};
// An independent elementary logical solver: expert seeds must stall here.
bool singlesSolve(std::array<uint8_t, 81> board) {
  bool changed = true;
  while (changed) {
    changed = false;
    for (int i = 0; i < 81; ++i) {
      if (board[i]) continue;
      uint16_t mask = candidates(board, i);
      if (__builtin_popcount(mask) == 1) {
        board[i] = __builtin_ctz(mask) + 1;
        changed = true;
      }
    }
    for (int unit = 0; unit < 27; ++unit) {
      for (int digit = 1; digit <= 9; ++digit) {
        int location = -1, count = 0;
        for (int j = 0; j < 9; ++j) {
          int cell = unit < 9    ? unit * 9 + j
                     : unit < 18 ? j * 9 + unit - 9
                                 : ((unit - 18) / 3 * 3 + j / 3) * 9 + (unit - 18) % 3 * 3 + j % 3;
          if (!board[cell] && (candidates(board, cell) & (1u << (digit - 1)))) {
            location = cell;
            ++count;
          }
        }
        if (count == 1) {
          board[location] = static_cast<uint8_t>(digit);
          changed = true;
        }
      }
    }
  }
  for (auto cell : board)
    if (!cell) return false;
  return true;
}
uint32_t hash(const uint8_t* bytes, size_t count) {
  uint32_t value = 2166136261u;
  for (size_t i = 0; i < count; ++i) value = (value ^ bytes[i]) * 16777619u;
  return value;
}
void seal(std::array<uint8_t, SudokuGame::SAVE_BYTES>& bytes) {
  uint32_t sum = hash(bytes.data(), 256);
  for (int i = 0; i < 4; ++i) bytes[256 + i] = static_cast<uint8_t>(sum >> (i * 8));
}
}  // namespace
int main() {
  std::set<std::string> boards;
  bool saw21 = false, saw23 = false;
  for (uint32_t seed = 0; seed < 48; ++seed) {
    SudokuGame game;
    game.generate(seed);
    Solver solver;
    int clues = 0;
    std::string key;
    for (int i = 0; i < 81; ++i) {
      CHECK(game.value(i) == game.given(i));
      CHECK(!game.conflicts(i));
      solver.board[i] = game.given(i);
      key += static_cast<char>('0' + game.given(i));
      clues += game.given(i) != 0;
    }
    if (seed == 0) CHECK(key == "003000000072005000100900008037000500000000030400060009000690000060007200000100004");
    CHECK(clues == 21 || clues == 23);
    saw21 |= clues == 21;
    saw23 |= clues == 23;
    CHECK(boards.insert(key).second);
    CHECK(!singlesSolve(solver.board));
    solver.search();
    CHECK(solver.solutions == 1);
    for (int i = 0; i < 81; ++i) {
      game.select(i);
      if (game.given(i))
        CHECK(!game.enter(9));
      else
        CHECK(game.enter(solver.solution[i]));
    }
    CHECK(game.complete());
  }
  CHECK(saw21 && saw23);
  SudokuGame game;
  game.generate(123);
  const int empty = game.selected();
  CHECK(!game.select(-1));
  CHECK(!game.select(81));
  CHECK(!game.enter(0));
  CHECK(!game.enter(10));
  game.toggleNotes();
  for (int i = 1; i <= 9; ++i) CHECK(game.enter(i));
  CHECK(game.notes(empty) == 511);
  CHECK(game.enter(5));
  CHECK(game.notes(empty) == (511 ^ 16));
  std::array<uint8_t, SudokuGame::SAVE_BYTES> record;
  game.encode(record);
  SudokuGame restored;
  CHECK(restored.decode(record));
  CHECK(restored.seed() == 123 && restored.selected() == empty && restored.notesMode());
  CHECK(restored.notes(empty) == game.notes(empty));
  std::array<uint8_t, SudokuGame::SAVE_BYTES> second;
  restored.encode(second);
  CHECK(second == record);
  for (size_t i = 0; i < record.size(); ++i) {
    auto broken = record;
    broken[i] ^= 1;
    CHECK(!restored.decode(broken));
  }
  auto malformed = record;
  malformed[250] = 81;
  seal(malformed);
  CHECK(!restored.decode(malformed));
  malformed = record;
  malformed[251] = 8;
  seal(malformed);
  CHECK(!restored.decode(malformed));
  malformed = record;
  malformed[7 + empty] = 10;
  seal(malformed);
  CHECK(!restored.decode(malformed));
  malformed = record;
  malformed[89 + empty * 2] = 2;
  seal(malformed);
  CHECK(!restored.decode(malformed));
  int given = 0;
  while (!game.given(given)) ++given;
  malformed = record;
  malformed[7 + given] = 0;
  seal(malformed);
  CHECK(!restored.decode(malformed));
  CHECK(restored.decode(record));
  CHECK(restored.erase());
  CHECK(!restored.notes(empty));
  restored.toggleNotes();
  CHECK(restored.enter(4));
  CHECK(restored.value(empty) == 4);
  CHECK(restored.enter(4));
  CHECK(!restored.value(empty));
  for (int cell = 0; cell < 81; ++cell) {
    if (!restored.given(cell)) continue;
    CHECK(restored.select(cell));
    CHECK(!restored.erase());
    CHECK(restored.value(cell) == restored.given(cell));
  }
  // Alternating slots preserve the verified copy through repeated failed writes.
  SudokuSaveSlots slots;
  CHECK(slots.active() == -1 && slots.target() == 0 && slots.nextRevision() == 1);
  game.encode(record, 1);
  uint32_t revision = 0;
  CHECK(restored.decode(record, &revision) && revision == 1);
  CHECK(slots.consider(0, revision));
  CHECK(slots.target() == 1);
  auto protectedCopy = record;
  auto failedSlot = record;
  for (int attempt = 0; attempt < 3; ++attempt) {
    failedSlot.fill(0);  // Truncate/short write of the inactive slot.
    CHECK(!restored.decode(failedSlot));
    CHECK(slots.active() == 0 && slots.target() == 1 && slots.nextRevision() == 2);
    CHECK(restored.decode(protectedCopy));
  }
  game.encode(failedSlot, 2);
  CHECK(restored.decode(failedSlot, &revision) && revision == 2);
  CHECK(slots.consider(1, revision) && slots.target() == 0);
  CHECK(!slots.consider(0, 1));
  SudokuSaveSlots wrapped;
  CHECK(wrapped.consider(1, 0xffffffffu));
  CHECK(wrapped.nextRevision() == 0);
  CHECK(wrapped.consider(0, 0) && wrapped.target() == 1);
  CHECK(!wrapped.consider(1, 0xffffffffu));
  CHECK(!wrapped.consider(2, 1));
  // Every difficulty has unique solutions and survives save/load with notes.
  for (int level = 0; level < 4; ++level) {
    for (uint32_t seed = 0; seed < 16; ++seed) {
      game.generate(seed, static_cast<SudokuGame::Difficulty>(level));
      Solver solver;
      for (int i = 0; i < 81; ++i) solver.board[i] = game.given(i);
      CHECK(singlesSolve(solver.board) == (level < 2));
      solver.search();
      CHECK(solver.solutions == 1);
      game.toggleNotes();
      CHECK(game.enter(3));
      game.encode(record, 42);
      CHECK(restored.decode(record, &revision));
      CHECK(revision == 42 && restored.difficulty() == game.difficulty());
      restored.encode(second, 42);
      CHECK(record == second);
      for (int i = 0; i < 81; ++i) {
        restored.select(i);
        if (!restored.given(i)) {
          if (restored.notesMode()) restored.toggleNotes();
          CHECK(restored.enter(solver.solution[i]));
        }
      }
      CHECK(restored.complete());
    }
  }
  // Version 1 has no difficulty bits and retains its original expert grid.
  game.generate(123);
  game.toggleNotes();
  CHECK(game.enter(3));
  game.encode(record, 27);
  record[2] = 1;
  record[251] = 1;
  seal(record);
  CHECK(restored.decode(record, &revision));
  CHECK(restored.difficulty() == SudokuGame::Difficulty::Expert && restored.notesMode() && revision == 27);
  for (int i = 0; i < 81; ++i) {
    CHECK(restored.given(i) == game.given(i));
    CHECK(restored.value(i) == game.value(i));
    CHECK(restored.notes(i) == game.notes(i));
  }
  std::printf("Sudoku: %u checks passed; game state %zu bytes; 48 unique expert variants verified\n", checks,
              sizeof(SudokuGame));
}
