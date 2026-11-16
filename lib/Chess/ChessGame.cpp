#include "ChessGame.h"

using namespace chess;

namespace {
constexpr uint32_t MAGIC = 0x32534843;  // "CHS2"
constexpr size_t HASH_VERSION_AT = 79;  // formerly reserved byte, included in checksum
constexpr uint8_t HASH_VERSION = 1;

uint32_t checksum(const uint8_t* data, size_t size) {
  uint32_t value = 2166136261u;
  for (size_t i = 0; i < size; ++i) {
    value ^= data[i];
    value *= 16777619u;
  }
  return value;
}

uint32_t recordChecksum(const std::array<uint8_t, ChessGame::SAVE_BYTES>& record) {
  return checksum(record.data(), ChessGame::CHECKSUM_AT) ^
         checksum(record.data() + ChessGame::NOTATION_AT, ChessGame::SAVE_BYTES - ChessGame::NOTATION_AT);
}

bool insufficientMaterial(const Position& position) {
  int minors = 0;
  for (const uint8_t piece : position.board) {
    switch (kindOf(piece)) {
      case None:
      case King:
        break;
      case Bishop:
      case Knight:
        ++minors;
        break;
      default:
        return false;
    }
  }
  return minors <= 1;
}
}  // namespace

void ChessGame::start(const Mode mode, const uint8_t level) {
  position_.reset();
  mode_ = mode;
  level_ = level < LEVELS ? level : LEVELS - 1;
  lastMove_ = NO_MOVE;
  lastNotation_.fill(0);
  history_[0] = position_.hash();
  historyCount_ = 1;
  undoCount_ = 0;
}

bool ChessGame::play(const Move move) {
  if (over() || !position_.isLegal(move)) return false;
  if (undoCount_ == undoSteps_.size()) {
    undoSteps_[0] = undoSteps_[1];
    --undoCount_;
  }
  auto& step = undoSteps_[undoCount_++];
  step.position = position_;
  step.lastMove = lastMove_;
  step.notation = lastNotation_;
  step.historyCount = historyCount_;
  lastNotation_.fill(0);
  position_.formatMove(move, lastNotation_.data());
  position_.make(move);
  lastMove_ = move;
  if (position_.halfmove == 0) historyCount_ = 0;
  step.historyIndex = historyCount_;
  if (historyCount_ < HISTORY) step.previousHistoryHash = history_[historyCount_];
  if (historyCount_ < HISTORY) history_[historyCount_++] = position_.hash();
  return true;
}

bool ChessGame::undo() {
  if (!canUndo()) return false;
  const auto& step = undoSteps_[--undoCount_];
  position_ = step.position;
  lastMove_ = step.lastMove;
  lastNotation_ = step.notation;
  historyCount_ = step.historyCount;
  if (step.historyIndex < HISTORY) history_[step.historyIndex] = step.previousHistoryHash;
  return true;
}

ChessGame::Status ChessGame::status() const {
  Move moves[MAX_MOVES];
  if (position_.legalMoves(moves) == 0) return inCheck() ? Status::Checkmate : Status::Stalemate;
  if (position_.halfmove >= 100) return Status::FiftyMoves;
  if (insufficientMaterial(position_)) return Status::Material;
  int seen = 0;
  const uint64_t current = position_.hash();
  for (int i = 0; i < historyCount_; ++i) seen += history_[i] == current;
  return seen >= 3 ? Status::Repetition : Status::Playing;
}

void ChessGame::encode(std::array<uint8_t, SAVE_BYTES>& record) const {
  record.fill(0);
  size_t at = 0;
  const auto put = [&](uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) record[at++] = static_cast<uint8_t>(value >> (8 * i));
  };
  put(MAGIC, 4);
  for (const uint8_t square : position_.board) put(square, 1);
  put(position_.side, 1);
  put(position_.castling, 1);
  put(position_.ep, 1);
  put(position_.halfmove, 1);
  put(position_.fullmove, 2);
  put(static_cast<uint8_t>(mode_), 1);
  put(level_, 1);
  put(lastMove_, 2);
  put(historyCount_, 1);
  at = NOTATION_AT;
  for (const char ch : lastNotation_) put(static_cast<uint8_t>(ch), 1);
  at = HISTORY_AT;
  for (size_t i = 0; i < HISTORY; ++i) {
    put(static_cast<uint32_t>(history_[i]), 4);
    put(static_cast<uint32_t>(history_[i] >> 32), 4);
  }
  record[HASH_VERSION_AT] = HASH_VERSION;
  at = CHECKSUM_AT;
  put(recordChecksum(record), 4);
}

bool ChessGame::decode(const std::array<uint8_t, SAVE_BYTES>& record) {
  undoCount_ = 0;
  size_t at = 0;
  const auto get = [&](int bytes) {
    uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) value |= static_cast<uint32_t>(record[at++]) << (8 * i);
    return value;
  };
  if (get(4) != MAGIC) return false;
  at = CHECKSUM_AT;
  if (get(4) != recordChecksum(record)) return false;
  if (record[HASH_VERSION_AT] != HASH_VERSION) return false;
  at = 4;
  int kings[2] = {0, 0};
  for (auto& square : position_.board) {
    square = static_cast<uint8_t>(get(1));
    if ((square & ~0x0F) || (square && (kindOf(square) == None || kindOf(square) > Pawn))) return false;
    if (kindOf(square) == King) ++kings[colorOf(square)];
  }
  if (kings[0] != 1 || kings[1] != 1) return false;
  const uint32_t side = get(1);
  position_.side = side ? Black : White;
  position_.castling = static_cast<uint8_t>(get(1) & 15);
  position_.ep = static_cast<uint8_t>(get(1));
  position_.halfmove = static_cast<uint8_t>(get(1));
  position_.fullmove = static_cast<uint16_t>(get(2));
  const uint32_t mode = get(1);
  level_ = static_cast<uint8_t>(get(1));
  lastMove_ = static_cast<Move>(get(2));
  historyCount_ = static_cast<uint8_t>(get(1));
  if (side > 1 || position_.ep > NO_SQUARE || mode > 1 || level_ >= LEVELS || historyCount_ > HISTORY) return false;
  mode_ = static_cast<Mode>(mode);
  at = NOTATION_AT;
  for (char& ch : lastNotation_) ch = static_cast<char>(get(1));
  if (lastNotation_.back() != '\0') return false;
  at = HISTORY_AT;
  for (auto& entry : history_) {
    entry = get(4);
    entry |= static_cast<uint64_t>(get(4)) << 32;
  }
  // The opponent's king must not be capturable.
  return !position_.inCheck(chess::opponent(position_.side));
}
