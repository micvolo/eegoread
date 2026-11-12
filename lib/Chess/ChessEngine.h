#pragma once

#include <cstdint>

#include "ChessPosition.h"

// Alpha-beta search with quiescence and a material/piece-square evaluation.
// Allocate on the heap: the move stack is about 12 KB.
class ChessEngine {
 public:
  struct Level {
    uint8_t depth;
    bool quiescence;
    int16_t noise;  // random root bonus in centipawns; weakens easy levels
    uint32_t timeMs;
  };
  static Level level(uint8_t index);

  using Clock = uint32_t (*)();
  using Yield = void (*)();
  // Returns NO_MOVE only when the side to move has no legal move.
  chess::Move bestMove(const chess::Position& position, uint8_t levelIndex, uint32_t seed, Clock clock,
                       Yield yield = nullptr);
  uint32_t nodes() const { return nodes_; }
  static int evaluate(const chess::Position& position);

 private:
  static constexpr int STACK = 6144;
  chess::Move stack_[STACK];
  chess::Position position_{};
  uint32_t nodes_ = 0;
  uint32_t deadline_ = 0;
  bool aborted_ = false;
  bool quiescence_ = true;
  Clock clock_ = nullptr;
  Yield yield_ = nullptr;

  bool timeUp();
  int search(int depth, int alpha, int beta, int ply, int sp);
  int quiesce(int alpha, int beta, int ply, int sp);
  int order(int sp, int count) const;
  int moveScore(chess::Move move) const;
};
