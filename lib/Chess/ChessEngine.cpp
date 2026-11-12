#include "ChessEngine.h"

using namespace chess;

namespace {
constexpr int MATE = 30000;
constexpr int INFINITE = 32000;
constexpr int MAX_QUIESCENCE_PLY = 32;
constexpr int VALUE[7] = {0, 0, 900, 500, 330, 320, 100};

// Piece-square tables from White's side, rank 8 first (Michniewski).
constexpr int8_t PAWN[64] = {0,  0,   0,  0, 0,  0,  0,  0,   50,  50, 50, 50, 50, 50, 50, 50, 10, 10, 20, 30, 30,  20,
                             10, 10,  5,  5, 10, 25, 25, 10,  5,   5,  0,  0,  0,  20, 20, 0,  0,  0,  5,  -5, -10, 0,
                             0,  -10, -5, 5, 5,  10, 10, -20, -20, 10, 10, 5,  0,  0,  0,  0,  0,  0,  0,  0};
constexpr int8_t KNIGHT[64] = {-50, -40, -30, -30, -30, -30, -40, -50, -40, -20, 0,   0,   0,   0,   -20, -40,
                               -30, 0,   10,  15,  15,  10,  0,   -30, -30, 5,   15,  20,  20,  15,  5,   -30,
                               -30, 0,   15,  20,  20,  15,  0,   -30, -30, 5,   10,  15,  15,  10,  5,   -30,
                               -40, -20, 0,   5,   5,   0,   -20, -40, -50, -40, -30, -30, -30, -30, -40, -50};
constexpr int8_t BISHOP[64] = {-20, -10, -10, -10, -10, -10, -10, -20, -10, 0,   0,   0,   0,   0,   0,   -10,
                               -10, 0,   5,   10,  10,  5,   0,   -10, -10, 5,   5,   10,  10,  5,   5,   -10,
                               -10, 0,   10,  10,  10,  10,  0,   -10, -10, 10,  10,  10,  10,  10,  10,  -10,
                               -10, 5,   0,   0,   0,   0,   5,   -10, -20, -10, -10, -10, -10, -10, -10, -20};
constexpr int8_t ROOK[64] = {0, 0,  0,  0,  0,  0, 0, 0, 5, 10, 10, 10, 10, 10, 10, 5, -5, 0,  0,  0, 0, 0,
                             0, -5, -5, 0,  0,  0, 0, 0, 0, -5, -5, 0,  0,  0,  0,  0, 0,  -5, -5, 0, 0, 0,
                             0, 0,  0,  -5, -5, 0, 0, 0, 0, 0,  0,  -5, 0,  0,  0,  5, 5,  0,  0,  0};
constexpr int8_t QUEEN[64] = {-20, -10, -10, -5, -5, -10, -10, -20, -10, 0,   0,   0,  0,  0,   0,   -10,
                              -10, 0,   5,   5,  5,  5,   0,   -10, -5,  0,   5,   5,  5,  5,   0,   -5,
                              0,   0,   5,   5,  5,  5,   0,   -5,  -10, 5,   5,   5,  5,  5,   0,   -10,
                              -10, 0,   5,   0,  0,  0,   0,   -10, -20, -10, -10, -5, -5, -10, -10, -20};
constexpr int8_t KING_MIDDLE[64] = {-30, -40, -40, -50, -50, -40, -40, -30, -30, -40, -40, -50, -50, -40, -40, -30,
                                    -30, -40, -40, -50, -50, -40, -40, -30, -30, -40, -40, -50, -50, -40, -40, -30,
                                    -20, -30, -30, -40, -40, -30, -30, -20, -10, -20, -20, -20, -20, -20, -20, -10,
                                    20,  20,  0,   0,   0,   0,   20,  20,  20,  30,  10,  0,   0,   10,  30,  20};
constexpr int8_t KING_END[64] = {-50, -40, -30, -20, -20, -30, -40, -50, -30, -20, -10, 0,   0,   -10, -20, -30,
                                 -30, -10, 20,  30,  30,  20,  -10, -30, -30, -10, 30,  40,  40,  30,  -10, -30,
                                 -30, -10, 30,  40,  40,  30,  -10, -30, -30, -10, 20,  30,  30,  20,  -10, -30,
                                 -30, -30, 0,   0,   0,   0,   -30, -30, -50, -30, -30, -30, -30, -30, -30, -50};
}  // namespace

ChessEngine::Level ChessEngine::level(const uint8_t index) {
  static constexpr Level LEVELS[] = {
      {1, false, 120, 1000}, {2, true, 30, 2000}, {4, true, 0, 4000}, {6, true, 0, 8000}};
  return LEVELS[index < 4 ? index : 3];
}

int ChessEngine::evaluate(const Position& position) {
  int officers = 0;
  for (const uint8_t piece : position.board)
    if (kindOf(piece) != Pawn) officers += VALUE[kindOf(piece)];
  const bool endgame = officers <= 2600;
  int score = 0;
  for (int square = 0; square < 64; ++square) {
    const uint8_t piece = position.board[square];
    if (!piece) continue;
    const int index = colorOf(piece) == White ? square ^ 56 : square;
    int value = VALUE[kindOf(piece)];
    switch (kindOf(piece)) {
      case Pawn:
        value += PAWN[index];
        break;
      case Knight:
        value += KNIGHT[index];
        break;
      case Bishop:
        value += BISHOP[index];
        break;
      case Rook:
        value += ROOK[index];
        break;
      case Queen:
        value += QUEEN[index];
        break;
      case King:
        value += endgame ? KING_END[index] : KING_MIDDLE[index];
        break;
      default:
        break;
    }
    score += colorOf(piece) == White ? value : -value;
  }
  return position.side == White ? score : -score;
}

bool ChessEngine::timeUp() {
  if (yield_) yield_();
  return static_cast<int32_t>(clock_() - deadline_) >= 0;
}

int ChessEngine::moveScore(const Move move) const {
  const int to = moveTo(move);
  const Kind attacker = kindOf(position_.board[moveFrom(move)]);
  Kind victim = kindOf(position_.board[to]);
  if (attacker == Pawn && to == position_.ep && (moveFrom(move) & 7) != (to & 7)) victim = Pawn;
  if (victim) return 10000 + VALUE[victim] * 10 - VALUE[attacker] / 10;
  if (movePromotion(move)) return 9000 + VALUE[movePromotion(move)];
  return 0;
}

int ChessEngine::order(const int start, const int count) const {
  int best = start;
  int bestScore = -1;
  for (int i = start; i < start + count; ++i) {
    const int score = moveScore(stack_[i]);
    if (score > bestScore) {
      bestScore = score;
      best = i;
    }
  }
  return best;
}

int ChessEngine::quiesce(int alpha, const int beta, const int ply, const int sp) {
  if ((++nodes_ & 1023) == 0 && timeUp()) aborted_ = true;
  if (aborted_) return 0;
  const int stand = evaluate(position_);
  if (stand >= beta) return stand;
  if (stand > alpha) alpha = stand;
  if (ply >= MAX_QUIESCENCE_PLY || sp + MAX_MOVES > STACK) return alpha;
  const Color mover = position_.side;
  const int count = position_.pseudoMoves(stack_ + sp, true);
  for (int i = 0; i < count; ++i) {
    const int pick = order(sp + i, count - i);
    const Move move = stack_[pick];
    stack_[pick] = stack_[sp + i];
    stack_[sp + i] = move;
    const Undo undo = position_.make(move);
    if (position_.inCheck(mover)) {
      position_.unmake(move, undo);
      continue;
    }
    const int score = -quiesce(-beta, -alpha, ply + 1, sp + count);
    position_.unmake(move, undo);
    if (aborted_) return 0;
    if (score >= beta) return score;
    if (score > alpha) alpha = score;
  }
  return alpha;
}

int ChessEngine::search(const int depth, int alpha, const int beta, const int ply, const int sp) {
  if ((++nodes_ & 1023) == 0 && timeUp()) aborted_ = true;
  if (aborted_) return 0;
  if (position_.halfmove >= 100) return 0;
  if (depth <= 0) return quiescence_ ? quiesce(alpha, beta, ply, sp) : evaluate(position_);
  if (sp + MAX_MOVES > STACK) return evaluate(position_);
  const Color mover = position_.side;
  const int count = position_.pseudoMoves(stack_ + sp);
  int legal = 0;
  for (int i = 0; i < count; ++i) {
    const int pick = order(sp + i, count - i);
    const Move move = stack_[pick];
    stack_[pick] = stack_[sp + i];
    stack_[sp + i] = move;
    const Undo undo = position_.make(move);
    if (position_.inCheck(mover)) {
      position_.unmake(move, undo);
      continue;
    }
    ++legal;
    const int score = -search(depth - 1, -beta, -alpha, ply + 1, sp + count);
    position_.unmake(move, undo);
    if (aborted_) return 0;
    if (score >= beta) return score;
    if (score > alpha) alpha = score;
  }
  if (!legal) return position_.inCheck(mover) ? -MATE + ply : 0;
  return alpha;
}

Move ChessEngine::bestMove(const Position& position, const uint8_t levelIndex, uint32_t seed, const Clock clock,
                           const Yield yield) {
  const Level settings = level(levelIndex);
  position_ = position;
  nodes_ = 0;
  aborted_ = false;
  quiescence_ = settings.quiescence;
  clock_ = clock;
  yield_ = yield;
  deadline_ = clock() + settings.timeMs;
  Move* root = stack_;
  const int count = position_.legalMoves(root);
  if (count == 0) return NO_MOVE;
  int16_t bonus[MAX_MOVES];
  for (int i = 0; i < count; ++i) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    bonus[i] = settings.noise ? static_cast<int16_t>(seed % (2 * settings.noise + 1)) - settings.noise : 0;
  }
  Move best = root[0];
  for (int depth = 1; depth <= settings.depth; ++depth) {
    for (int i = 0; i < count; ++i) {
      if (root[i] != best) continue;
      const Move move = root[0];
      const int16_t noise = bonus[0];
      root[0] = root[i];
      bonus[0] = bonus[i];
      root[i] = move;
      bonus[i] = noise;
      break;
    }
    Move iterationBest = NO_MOVE;
    int iterationScore = -INFINITE;
    for (int i = 0; i < count; ++i) {
      // Noisy levels need each root score exactly, so they skip the window.
      const int alpha = settings.noise ? -INFINITE : iterationScore;
      const Undo undo = position_.make(root[i]);
      int score = -search(depth - 1, -INFINITE, -alpha, 1, count);
      position_.unmake(root[i], undo);
      if (aborted_) break;
      score += bonus[i];
      if (score > iterationScore) {
        iterationScore = score;
        iterationBest = root[i];
      }
    }
    // An interrupted iteration still searched the previous best first.
    if (iterationBest != NO_MOVE) best = iterationBest;
    if (aborted_ || iterationScore >= MATE - 100) break;
  }
  return best;
}
