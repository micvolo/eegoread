#pragma once

#include <cstdint>

#include "ChessPosition.h"

// Alpha-beta search with quiescence, transposition table (strong levels),
// killer/history ordering, null-move pruning, late-move reductions and a
// material/piece-square/pawn-structure evaluation.
// Allocate on the heap: the engine is about 40 KB (plus a 1.5 MB table in
// PSRAM for strong levels, allocated per search).
class ChessEngine {
 public:
  struct Level {
    uint8_t depth;
    bool quiescence;
    int16_t noise;  // random root bonus in centipawns; weakens easy levels
    uint32_t timeMs;
    bool table;  // use a transposition table
  };
  static constexpr int LEVELS = 3;
  static Level level(uint8_t index);

  using Clock = uint32_t (*)();
  using Yield = void (*)();
  ~ChessEngine();
  // Returns NO_MOVE only when the side to move has no legal move.
  chess::Move bestMove(const chess::Position& position, uint8_t levelIndex, uint32_t seed, Clock clock,
                       Yield yield = nullptr);
  uint32_t nodes() const { return nodes_; }
  uint8_t depthReached() const { return depthReached_; }
  static int evaluate(const chess::Position& position);

 private:
  static constexpr int STACK = 6144;
  static constexpr int MAX_PLY = 64;
  struct Entry {
    uint32_t key;
    chess::Move move;
    int16_t score;
    int8_t depth;
    uint8_t flag;
  };
  static constexpr uint32_t TABLE_SIZE = 1u << 17;

  chess::Move stack_[STACK];
  int16_t scores_[STACK];
  chess::Move killers_[MAX_PLY][2];
  uint16_t history_[2][64][64];
  Entry* table_ = nullptr;
  chess::Position position_{};
  uint32_t nodes_ = 0;
  uint32_t deadline_ = 0;
  uint8_t depthReached_ = 0;
  bool aborted_ = false;
  bool quiescence_ = true;
  Clock clock_ = nullptr;
  Yield yield_ = nullptr;

  bool timeUp();
  int search(int depth, int alpha, int beta, int ply, int sp, bool allowNull);
  int quiesce(int alpha, int beta, int ply, int sp);
  int order(int sp, int count) const;
  int moveScore(chess::Move move) const;
  int16_t orderScore(chess::Move move, chess::Move tableMove, int ply) const;
  bool isQuiet(chess::Move move) const;
  bool hasPieces(chess::Color color) const;
  uint64_t key() const;
};
