#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace checkers {
enum Color : uint8_t { White = 0, Black = 1 };

constexpr int MAX_MOVES = 48;
constexpr int8_t NO_SQUARE = -1;
// Italian draughts: dark squares have the bottom-right corner (h1) dark.
constexpr uint64_t DARK_SQUARES = 0x55AA55AA55AA55AAULL;

struct Move {
  uint8_t steps[13] = {};  // steps[0] = from, steps[1..len] = landing squares
  uint8_t len = 0;         // 0 = none, 1 = simple move or single capture, >1 = multi-capture
  bool capture = false;
  uint64_t captured = 0;  // bitmask of captured opponent pieces

  uint8_t from() const { return steps[0]; }
  uint8_t to() const { return steps[len]; }
  bool valid() const { return len > 0; }
  bool operator==(const Move& other) const {
    if (len != other.len || capture != other.capture || captured != other.captured) return false;
    for (uint8_t i = 0; i <= len; ++i)
      if (steps[i] != other.steps[i]) return false;
    return true;
  }
};

// Square 0 is a1 (bottom left), 63 is h8 (top right).
// Playable dark squares satisfy ((rank + file) & 1) == 1 (h1 and a8 are dark).
struct Board {
  uint64_t pieces[2] = {};  // all pieces of each color (men + kings)
  uint64_t kings = 0;       // subset of (pieces[0] | pieces[1]) that are kings
  Color side = White;
  uint8_t halfmove = 0;  // plies since last man move or capture (draw at 80)

  // Fills `out` with legal moves under Italian draughts rules (mandatory capture
  // with quantity, king-mover, king-count, and king-first priority).
  // Returns the number of legal moves written (up to MAX_MOVES).
  int legalMoves(Move* out) const;
  bool hasCapture() const;
  bool hasLegalMove() const;
  bool isLegal(const Move& move) const;
  void play(const Move& move);
  int count(Color color) const;
  int countKings(Color color) const;
  uint64_t hash() const;

  static Board initial();
  static bool isDark(int square) { return square >= 0 && square < 64 && (((square >> 3) + (square & 7)) & 1) != 0; }
};

using YieldFn = void (*)();
using ClockFn = uint32_t (*)();

// Alpha-beta search; returns a legal Move, or an invalid Move (len == 0) when none exists.
Move bestMove(const Board& board, uint8_t level, uint32_t seed, ClockFn clock, YieldFn yield);
}  // namespace checkers

// A game: board plus repetition history, undo stack, mode and outcome.
class CheckersGame {
 public:
  enum class Mode : uint8_t { OnePlayer, TwoPlayers };
  enum class Status : uint8_t { Playing, WhiteWins, BlackWins, Draw };
  static constexpr int LEVELS = 3;        // easy, medium, hard
  static constexpr size_t HISTORY = 81;   // positions since the last capture or man move
  static constexpr size_t MAX_UNDO = 16;  // recent plies kept in RAM for Undo
  static constexpr size_t CHECKSUM_AT = 36;
  static constexpr size_t HISTORY_AT = 40;
  static constexpr size_t SAVE_BYTES = HISTORY_AT + HISTORY * 8;

  void start(Mode mode, uint8_t level);
  bool play(const checkers::Move& move);
  bool canUndo(uint8_t plies = 1) const { return plies != 0 && undoCount_ >= plies; }
  bool undo();
  Status status() const;
  bool over() const { return status() != Status::Playing; }
  // The engine plays Black in single-player games (the human plays White).
  bool engineToMove() const { return mode_ == Mode::OnePlayer && board_.side == checkers::Black && !over(); }

  const checkers::Board& board() const { return board_; }
  Mode mode() const { return mode_; }
  uint8_t level() const { return level_; }
  int8_t lastFrom() const { return lastFrom_; }
  int8_t lastTo() const { return lastTo_; }

  void encode(std::array<uint8_t, SAVE_BYTES>& record) const;
  bool decode(const std::array<uint8_t, SAVE_BYTES>& record);

 private:
  struct UndoStep {
    checkers::Board board;
    uint64_t previousHistoryHash;
    int8_t lastFrom;
    int8_t lastTo;
    uint8_t historyCount;
    uint8_t historyIndex;
  };
  std::array<UndoStep, MAX_UNDO> undoSteps_{};
  uint8_t undoCount_ = 0;
  checkers::Board board_{};
  std::array<uint64_t, HISTORY> history_{};
  uint8_t historyCount_ = 0;
  Mode mode_ = Mode::OnePlayer;
  uint8_t level_ = 1;
  int8_t lastFrom_ = checkers::NO_SQUARE;
  int8_t lastTo_ = checkers::NO_SQUARE;
};
