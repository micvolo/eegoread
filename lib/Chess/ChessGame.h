#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "ChessPosition.h"

// A game: position plus the repetition history, mode and outcome.
class ChessGame {
 public:
  enum class Mode : uint8_t { OnePlayer, TwoPlayers };
  enum class Status : uint8_t { Playing, Checkmate, Stalemate, FiftyMoves, Repetition, Material };
  static constexpr int LEVELS = 3;        // easy, medium, hard
  static constexpr size_t HISTORY = 101;  // positions since the last capture or pawn move
  static constexpr size_t CHECKSUM_AT = 80;
  static constexpr size_t NOTATION_AT = CHECKSUM_AT + 4;
  static constexpr size_t HISTORY_AT = NOTATION_AT + chess::Position::NOTATION_BYTES;
  static constexpr size_t SAVE_BYTES = HISTORY_AT + HISTORY * 8;

  void start(Mode mode, uint8_t level);
  // Plays a legal move; returns false and changes nothing otherwise.
  bool play(chess::Move move);
  bool canUndo(uint8_t plies = 1) const { return plies != 0 && undoCount_ >= plies; }
  bool undo();
  Status status() const;
  bool over() const { return status() != Status::Playing; }
  bool inCheck() const { return position_.inCheck(position_.side); }
  // The engine's side in single-player games (the human plays White).
  bool engineToMove() const { return mode_ == Mode::OnePlayer && position_.side == chess::Black && !over(); }

  const chess::Position& position() const { return position_; }
  Mode mode() const { return mode_; }
  uint8_t level() const { return level_; }
  chess::Move lastMove() const { return lastMove_; }
  const char* lastNotation() const { return lastNotation_.data(); }

  void encode(std::array<uint8_t, SAVE_BYTES>& record) const;
  // Failure leaves the game unspecified; the caller starts a new game.
  bool decode(const std::array<uint8_t, SAVE_BYTES>& record);

 private:
  struct UndoStep {
    chess::Position position;
    uint64_t previousHistoryHash;
    chess::Move lastMove;
    std::array<char, chess::Position::NOTATION_BYTES> notation;
    uint8_t historyCount;
    uint8_t historyIndex;
  };
  // Two plies let single-player Undo return to the human's previous turn.
  std::array<UndoStep, 2> undoSteps_{};
  uint8_t undoCount_ = 0;
  chess::Position position_{};
  std::array<uint64_t, HISTORY> history_{};
  uint8_t historyCount_ = 0;
  Mode mode_ = Mode::OnePlayer;
  uint8_t level_ = 1;
  chess::Move lastMove_ = chess::NO_MOVE;
  std::array<char, chess::Position::NOTATION_BYTES> lastNotation_{};
};
