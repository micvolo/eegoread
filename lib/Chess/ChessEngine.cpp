#include "ChessEngine.h"

#include <new>

using namespace chess;

namespace {
constexpr int MATE = 30000;
constexpr int INFINITE = 32000;
constexpr int MAX_QUIESCENCE_PLY = 32;
constexpr int VALUE[7] = {0, 0, 900, 500, 330, 320, 100};
constexpr int PASSED[8] = {0, 5, 10, 20, 35, 60, 100, 0};  // by rank from the pawn's side
enum : uint8_t { EXACT, LOWER, UPPER };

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
  // Easy blunders on purpose; medium sees short tactics; hard thinks for up to
  // 12 s with every search improvement and no randomness.
  static constexpr Level LEVELS[] = {
      {1, false, 120, 1000, false}, {3, true, 20, 3000, false}, {64, true, 0, 12000, true}};
  return LEVELS[index < 3 ? index : 2];
}

ChessEngine::~ChessEngine() { delete[] table_; }

int ChessEngine::evaluate(const Position& position) {
  int officers = 0, bishops[2] = {0, 0};
  int pawnsOnFile[2][8] = {};
  int whiteLowest[8], blackHighest[8];
  for (int f = 0; f < 8; ++f) whiteLowest[f] = 8, blackHighest[f] = -1;
  for (int square = 0; square < 64; ++square) {
    const uint8_t piece = position.board[square];
    if (!piece) continue;
    const Kind kind = kindOf(piece);
    const Color color = colorOf(piece);
    if (kind != Pawn) officers += VALUE[kind];
    if (kind == Bishop) ++bishops[color];
    if (kind == Pawn) {
      const int file = square & 7, rank = square >> 3;
      ++pawnsOnFile[color][file];
      if (color == White && rank < whiteLowest[file]) whiteLowest[file] = rank;
      if (color == Black && rank > blackHighest[file]) blackHighest[file] = rank;
    }
  }
  const bool endgame = officers <= 2600;
  int score = 0;
  for (int c = 0; c < 2; ++c)
    if (bishops[c] >= 2) score += c == White ? 30 : -30;
  for (int square = 0; square < 64; ++square) {
    const uint8_t piece = position.board[square];
    if (!piece) continue;
    const Color color = colorOf(piece);
    const int index = color == White ? square ^ 56 : square;
    const int file = square & 7, rank = square >> 3;
    int value = VALUE[kindOf(piece)];
    switch (kindOf(piece)) {
      case Pawn: {
        value += PAWN[index];
        if (pawnsOnFile[color][file] > 1) value -= 12;
        const bool left = file > 0 && pawnsOnFile[color][file - 1];
        const bool right = file < 7 && pawnsOnFile[color][file + 1];
        if (!left && !right) value -= 12;
        bool passed = true;
        for (int f = file > 0 ? file - 1 : 0; f <= (file < 7 ? file + 1 : 7); ++f) {
          if (color == White ? blackHighest[f] > rank : whiteLowest[f] < rank) passed = false;
        }
        if (passed) value += PASSED[color == White ? rank : 7 - rank] * (endgame ? 2 : 1);
        break;
      }
      case Knight:
        value += KNIGHT[index];
        break;
      case Bishop:
        value += BISHOP[index];
        break;
      case Rook:
        value += ROOK[index];
        if (!pawnsOnFile[color][file]) value += pawnsOnFile[opponent(color)][file] ? 10 : 20;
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
    score += color == White ? value : -value;
  }
  return position.side == White ? score : -score;
}

bool ChessEngine::timeUp() {
  if (yield_) yield_();
  return static_cast<int32_t>(clock_() - deadline_) >= 0;
}

uint64_t ChessEngine::key() const {
  // Zobrist-style key from a mixing function: no tables in RAM.
  const auto mix = [](uint64_t z) {
    z += 0x9e3779b97f4a7c15ull;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
  };
  uint64_t value = position_.side == Black ? 0x5bd1e9955bd1e995ull : 0;
  for (int square = 0; square < 64; ++square)
    if (position_.board[square]) value ^= mix(position_.board[square] * 64 + square);
  value ^= mix(1024 + position_.castling);
  if (position_.ep < NO_SQUARE) value ^= mix(1040 + position_.ep);
  return value;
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

bool ChessEngine::isQuiet(const Move move) const { return moveScore(move) == 0; }

int16_t ChessEngine::orderScore(const Move move, const Move tableMove, const int ply) const {
  if (move == tableMove) return 30000;
  const int tactical = moveScore(move);
  if (tactical) return static_cast<int16_t>(tactical + 10000);  // 19000..29900
  if (move == killers_[ply][0]) return 18000;
  if (move == killers_[ply][1]) return 17000;
  return static_cast<int16_t>(history_[position_.side][moveFrom(move)][moveTo(move)]);
}

bool ChessEngine::hasPieces(const Color color) const {
  for (const uint8_t piece : position_.board)
    if (piece && colorOf(piece) == color && kindOf(piece) != Pawn && kindOf(piece) != King) return true;
  return false;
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

int ChessEngine::search(int depth, int alpha, const int beta, const int ply, const int sp, const bool allowNull) {
  if ((++nodes_ & 1023) == 0 && timeUp()) aborted_ = true;
  if (aborted_) return 0;
  if (position_.halfmove >= 100) return 0;
  const Color mover = position_.side;
  const bool check = position_.inCheck(mover);
  if (check && ply < MAX_PLY / 2) ++depth;  // never stop the search in the middle of a check
  if (depth <= 0) return quiescence_ ? quiesce(alpha, beta, ply, sp) : evaluate(position_);
  if (sp + MAX_MOVES > STACK || ply >= MAX_PLY - 1) return evaluate(position_);
  const bool pv = beta - alpha > 1;

  uint64_t hash = 0;
  Move tableMove = NO_MOVE;
  if (table_) {
    hash = key();
    const Entry& entry = table_[hash & (TABLE_SIZE - 1)];
    if (entry.key == static_cast<uint32_t>(hash >> 32)) {
      tableMove = entry.move;
      int stored = entry.score;
      if (stored > MATE - 200) stored -= ply;
      if (stored < -MATE + 200) stored += ply;
      if (!pv && entry.depth >= depth &&
          (entry.flag == EXACT || (entry.flag == LOWER && stored >= beta) || (entry.flag == UPPER && stored <= alpha)))
        return stored;
    }
  }

  // Null move: if passing still beats beta, this position is too good to need a full search.
  if (allowNull && !pv && !check && depth >= 3 && hasPieces(mover) && evaluate(position_) >= beta) {
    const uint8_t ep = position_.ep;
    position_.side = opponent(mover);
    position_.ep = NO_SQUARE;
    const int score = -search(depth - 3, -beta, -beta + 1, ply + 1, sp, false);
    position_.side = mover;
    position_.ep = ep;
    if (aborted_) return 0;
    if (score >= beta && score < MATE - 200) return beta;
  }

  const int count = position_.pseudoMoves(stack_ + sp);
  for (int i = 0; i < count; ++i) scores_[sp + i] = orderScore(stack_[sp + i], tableMove, ply);
  const int alphaStart = alpha;
  int legal = 0, best = -INFINITE;
  Move bestMove = NO_MOVE;
  for (int i = 0; i < count; ++i) {
    int pick = sp + i;
    for (int j = sp + i + 1; j < sp + count; ++j)
      if (scores_[j] > scores_[pick]) pick = j;
    const Move move = stack_[pick];
    const int16_t moveOrder = scores_[pick];
    stack_[pick] = stack_[sp + i];
    scores_[pick] = scores_[sp + i];
    stack_[sp + i] = move;
    scores_[sp + i] = moveOrder;
    const bool quiet = isQuiet(move);
    const Undo undo = position_.make(move);
    if (position_.inCheck(mover)) {
      position_.unmake(move, undo);
      continue;
    }
    ++legal;
    int score;
    if (legal == 1) {
      score = -search(depth - 1, -beta, -alpha, ply + 1, sp + count, true);
    } else {
      // Late quiet moves are probably bad: search them shallower first.
      int reduction = 0;
      if (depth >= 3 && quiet && legal > 3 && !check && !position_.inCheck(position_.side))
        reduction = legal > 10 ? 2 : 1;
      score = -search(depth - 1 - reduction, -alpha - 1, -alpha, ply + 1, sp + count, true);
      if (!aborted_ && score > alpha && (reduction || score < beta))
        score = -search(depth - 1, -beta, -alpha, ply + 1, sp + count, true);
    }
    position_.unmake(move, undo);
    if (aborted_) return 0;
    if (score > best) {
      best = score;
      bestMove = move;
    }
    if (score > alpha) alpha = score;
    if (alpha >= beta) {
      if (quiet) {
        if (killers_[ply][0] != move) {
          killers_[ply][1] = killers_[ply][0];
          killers_[ply][0] = move;
        }
        uint16_t& h = history_[mover][moveFrom(move)][moveTo(move)];
        h = static_cast<uint16_t>(h + depth * depth > 16000 ? 16000 : h + depth * depth);
      }
      break;
    }
  }
  if (!legal) return check ? -MATE + ply : 0;

  if (table_) {
    Entry& entry = table_[hash & (TABLE_SIZE - 1)];
    int stored = best;
    if (stored > MATE - 200) stored += ply;
    if (stored < -MATE + 200) stored -= ply;
    entry.key = static_cast<uint32_t>(hash >> 32);
    entry.move = bestMove;
    entry.score = static_cast<int16_t>(stored);
    entry.depth = static_cast<int8_t>(depth);
    entry.flag = best <= alphaStart ? UPPER : best >= beta ? LOWER : EXACT;
  }
  return best;
}

Move ChessEngine::bestMove(const Position& position, const uint8_t levelIndex, uint32_t seed, const Clock clock,
                           const Yield yield) {
  const Level settings = level(levelIndex);
  position_ = position;
  nodes_ = 0;
  depthReached_ = 0;
  aborted_ = false;
  quiescence_ = settings.quiescence;
  clock_ = clock;
  yield_ = yield;
  const uint32_t start = clock();
  deadline_ = start + settings.timeMs;
  for (auto& k : killers_) k[0] = k[1] = NO_MOVE;
  for (auto& side : history_)
    for (auto& from : side)
      for (auto& h : from) h = 0;
  if (settings.table && !table_) table_ = new (std::nothrow) Entry[TABLE_SIZE];
  if (!settings.table) {
    delete[] table_;
    table_ = nullptr;
  }
  if (table_)
    for (uint32_t i = 0; i < TABLE_SIZE; ++i) table_[i] = Entry{};

  Move* root = stack_;
  const int count = position_.legalMoves(root);
  if (count == 0) return NO_MOVE;
  if (count == 1) return root[0];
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
      const Undo undo = position_.make(root[i]);
      int score;
      if (settings.noise || i == 0) {
        // Noisy levels need each root score exactly, so they skip the window.
        const int alpha = settings.noise ? -INFINITE : iterationScore;
        score = -search(depth - 1, -INFINITE, -alpha, 1, count, true);
      } else {
        score = -search(depth - 1, -iterationScore - 1, -iterationScore, 1, count, true);
        if (!aborted_ && score > iterationScore) score = -search(depth - 1, -INFINITE, -iterationScore, 1, count, true);
      }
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
    if (!aborted_) depthReached_ = static_cast<uint8_t>(depth);
    if (aborted_ || iterationScore >= MATE - 100) break;
    // A new iteration costs several times the last one: do not start what cannot finish.
    if (settings.table && clock() - start > settings.timeMs / 3) break;
  }
  return best;
}
