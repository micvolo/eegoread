#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace othello {
enum Color : uint8_t { Black = 0, White = 1 };
constexpr int8_t PASS = -1;

// Square 0 is a1 (bottom left), 63 is h8.
struct Board {
  uint64_t discs[2] = {};
  Color side = Black;

  uint64_t legalMoves() const;
  // Returns the discs flipped by playing `square`; zero means illegal.
  uint64_t flips(int square) const;
  // Plays a legal move for the side to move and hands the turn over.
  void play(int square);
  int count(Color color) const;
  static Board initial();
};

using YieldFn = void (*)();
using ClockFn = uint32_t (*)();
// Alpha-beta search; returns a legal square, or PASS when there is none.
int bestMove(const Board& board, uint8_t level, uint32_t seed, ClockFn clock, YieldFn yield);
}  // namespace othello

// A game: board plus history for Undo, mode and outcome.
class OthelloGame {
 public:
  enum class Mode : uint8_t { OnePlayer, TwoPlayers };
  static constexpr int LEVELS = 3;  // easy, medium, hard
  static constexpr size_t MAX_PLIES = 61;  // 60 moves plus the initial position
  static constexpr size_t ENTRY_BYTES = 18;
  static constexpr size_t SAVE_BYTES = 8 + MAX_PLIES * ENTRY_BYTES;

  void start(Mode mode, uint8_t level);
  // Plays a legal move and passes for a side left without moves.
  bool play(int square);
  bool canUndo() const;
  void undo();
  bool over() const { return board().legalMoves() == 0; }
  // The engine plays White in single-player games.
  bool engineToMove() const { return mode_ == Mode::OnePlayer && board().side == othello::White && !over(); }
  // True when the side that just moved gets to move again.
  bool passed() const { return passed_[count_ - 1]; }

  const othello::Board& board() const { return boards_[count_ - 1]; }
  Mode mode() const { return mode_; }
  uint8_t level() const { return level_; }
  int8_t lastMove() const { return last_[count_ - 1]; }

  void encode(std::array<uint8_t, SAVE_BYTES>& record) const;
  bool decode(const std::array<uint8_t, SAVE_BYTES>& record);

 private:
  std::array<othello::Board, MAX_PLIES> boards_{};
  std::array<int8_t, MAX_PLIES> last_{};
  std::array<bool, MAX_PLIES> passed_{};
  uint8_t count_ = 1;
  Mode mode_ = Mode::OnePlayer;
  uint8_t level_ = 1;
};
