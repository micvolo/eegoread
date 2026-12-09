#include "CheckersGame.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>

namespace checkers {
namespace {
constexpr uint64_t WHITE_START = 0x0000000000AA55AAULL;
constexpr uint64_t BLACK_START = 0x55AA550000000000ULL;
constexpr uint64_t PROMO_RANK[2] = {0xFF00000000000000ULL, 0x00000000000000FFULL};
constexpr uint64_t CENTER_MASK = 0x00003C3C3C3C0000ULL & DARK_SQUARES;
constexpr uint64_t EDGE_MASK = 0x8181818181818181ULL & DARK_SQUARES;
// Main diagonal ("biscia"): a8 (56) down to h1 (7), where rank + file == 7.
constexpr uint64_t MAIN_DIAG = 0x0102040810204080ULL;

constexpr int8_t DR[4] = {1, 1, -1, -1};
constexpr int8_t DF[4] = {1, -1, 1, -1};

inline int popcount(const uint64_t b) { return __builtin_popcountll(b); }

inline uint64_t mix64(uint64_t x) {
  x += 0x9e3779b97f4a7c15ULL;
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

struct CaptureCollector {
  Move* out;
  int count = 0;
  uint32_t bestPriority = 0;

  void record(const uint8_t* path, const uint8_t depth, const bool isKing, const uint8_t kingsCaptured,
              const uint16_t kingOrder, const uint64_t captured) {
    // Italian draughts priority:
    // 1. Most pieces captured
    // 2. King capturing beats man capturing
    // 3. Most kings captured
    // 4. Capturing a king earlier in the sequence
    const uint32_t priority = (static_cast<uint32_t>(depth) << 20) | (isKing ? (1u << 19) : 0u) |
                              (static_cast<uint32_t>(kingsCaptured) << 15) | (static_cast<uint32_t>(kingOrder) << 3);
    if (priority < bestPriority) return;
    if (priority > bestPriority) {
      bestPriority = priority;
      count = 0;
    }
    if (count >= MAX_MOVES) return;
    Move& m = out[count++];
    m.len = depth;
    m.capture = true;
    m.captured = captured;
    for (uint8_t i = 0; i <= depth; ++i) m.steps[i] = path[i];
  }
};

void searchCaptures(const Board& b, const int sq, const bool isKing, const uint64_t occupied, const uint64_t enemy,
                    const uint64_t enemyKings, const uint64_t capturedMask, uint8_t* path, const uint8_t depth,
                    const uint8_t kingsCap, const uint16_t kingOrder, CaptureCollector& collector) {
  const int r = sq >> 3;
  const int f = sq & 7;
  const int dirStart = isKing ? 0 : (b.side == White ? 0 : 2);
  const int dirEnd = isKing ? 4 : (b.side == White ? 2 : 4);
  const int promoRank = b.side == White ? 7 : 0;

  bool extended = false;
  for (int d = dirStart; d < dirEnd; ++d) {
    const int landR = r + 2 * DR[d];
    const int landF = f + 2 * DF[d];
    if (landR < 0 || landR > 7 || landF < 0 || landF > 7) continue;
    const int midSq = (r + DR[d]) * 8 + (f + DF[d]);
    const uint64_t midBit = 1ULL << midSq;
    if (!(enemy & midBit) || (capturedMask & midBit)) continue;
    // Italian draughts: a man cannot capture a king.
    const bool capKing = (enemyKings & midBit) != 0;
    if (!isKing && capKing) continue;
    const int landSq = landR * 8 + landF;
    const uint64_t landBit = 1ULL << landSq;
    if (occupied & landBit) continue;

    extended = true;
    path[depth + 1] = static_cast<uint8_t>(landSq);
    const uint64_t nextCaptured = capturedMask | midBit;
    const uint8_t nextKingsCap = static_cast<uint8_t>(kingsCap + (capKing ? 1 : 0));
    const uint16_t nextKingOrder = static_cast<uint16_t>(kingOrder | (capKing ? (1u << (11 - depth)) : 0u));

    // A man promoted on the last rank ends its capture sequence immediately.
    if (!isKing && landR == promoRank) {
      collector.record(path, static_cast<uint8_t>(depth + 1), false, nextKingsCap, nextKingOrder, nextCaptured);
    } else {
      searchCaptures(b, landSq, isKing, occupied, enemy, enemyKings, nextCaptured, path,
                     static_cast<uint8_t>(depth + 1), nextKingsCap, nextKingOrder, collector);
    }
  }

  if (!extended && depth > 0) {
    collector.record(path, depth, isKing, kingsCap, kingOrder, capturedMask);
  }
}

bool pieceCanCapture(const Board& b, const int sq, const bool isKing, const uint64_t occupied, const uint64_t enemy,
                     const uint64_t enemyKings) {
  const int r = sq >> 3;
  const int f = sq & 7;
  const int dirStart = isKing ? 0 : (b.side == White ? 0 : 2);
  const int dirEnd = isKing ? 4 : (b.side == White ? 2 : 4);
  for (int d = dirStart; d < dirEnd; ++d) {
    const int landR = r + 2 * DR[d];
    const int landF = f + 2 * DF[d];
    if (landR < 0 || landR > 7 || landF < 0 || landF > 7) continue;
    const uint64_t midBit = 1ULL << ((r + DR[d]) * 8 + (f + DF[d]));
    if (!(enemy & midBit)) continue;
    if (!isKing && (enemyKings & midBit)) continue;
    const uint64_t landBit = 1ULL << (landR * 8 + landF);
    if (!(occupied & landBit)) return true;
  }
  return false;
}
}  // namespace

Board Board::initial() {
  Board b;
  b.pieces[White] = WHITE_START;
  b.pieces[Black] = BLACK_START;
  b.kings = 0;
  b.side = White;
  b.halfmove = 0;
  return b;
}

bool Board::hasCapture() const {
  const uint64_t own = pieces[side];
  const uint64_t enemy = pieces[side ^ 1];
  const uint64_t enemyKings = enemy & kings;
  const uint64_t all = own | enemy;
  for (uint64_t m = own; m; m &= m - 1) {
    const int sq = __builtin_ctzll(m);
    const bool isKing = (kings & (1ULL << sq)) != 0;
    if (pieceCanCapture(*this, sq, isKing, all & ~(1ULL << sq), enemy, enemyKings)) return true;
  }
  return false;
}

bool Board::hasLegalMove() const {
  if (hasCapture()) return true;
  const uint64_t own = pieces[side];
  const uint64_t all = own | pieces[side ^ 1];
  for (uint64_t m = own; m; m &= m - 1) {
    const int sq = __builtin_ctzll(m);
    const bool isKing = (kings & (1ULL << sq)) != 0;
    const int r = sq >> 3;
    const int f = sq & 7;
    const int dirStart = isKing ? 0 : (side == White ? 0 : 2);
    const int dirEnd = isKing ? 4 : (side == White ? 2 : 4);
    for (int d = dirStart; d < dirEnd; ++d) {
      const int nr = r + DR[d];
      const int nf = f + DF[d];
      if (nr < 0 || nr > 7 || nf < 0 || nf > 7) continue;
      if (!(all & (1ULL << (nr * 8 + nf)))) return true;
    }
  }
  return false;
}

int Board::legalMoves(Move* out) const {
  const uint64_t own = pieces[side];
  const uint64_t enemy = pieces[side ^ 1];
  const uint64_t enemyKings = enemy & kings;
  const uint64_t all = own | enemy;

  CaptureCollector collector{out, 0, 0};
  uint8_t path[13];
  for (uint64_t m = own; m; m &= m - 1) {
    const int sq = __builtin_ctzll(m);
    const uint64_t bit = 1ULL << sq;
    const bool isKing = (kings & bit) != 0;
    path[0] = static_cast<uint8_t>(sq);
    // The jumping piece vacates its origin square, while jumped pieces stay
    // on the board until the multi-capture finishes.
    searchCaptures(*this, sq, isKing, all & ~bit, enemy, enemyKings, 0, path, 0, 0, 0, collector);
  }
  if (collector.count > 0) return collector.count;

  int count = 0;
  for (uint64_t m = own; m; m &= m - 1) {
    const int sq = __builtin_ctzll(m);
    const bool isKing = (kings & (1ULL << sq)) != 0;
    const int r = sq >> 3;
    const int f = sq & 7;
    const int dirStart = isKing ? 0 : (side == White ? 0 : 2);
    const int dirEnd = isKing ? 4 : (side == White ? 2 : 4);
    for (int d = dirStart; d < dirEnd; ++d) {
      const int nr = r + DR[d];
      const int nf = f + DF[d];
      if (nr < 0 || nr > 7 || nf < 0 || nf > 7) continue;
      const int nsq = nr * 8 + nf;
      if (all & (1ULL << nsq)) continue;
      if (count >= MAX_MOVES) return count;
      Move& mv = out[count++];
      mv.steps[0] = static_cast<uint8_t>(sq);
      mv.steps[1] = static_cast<uint8_t>(nsq);
      mv.len = 1;
      mv.capture = false;
      mv.captured = 0;
    }
  }
  return count;
}

bool Board::isLegal(const Move& move) const {
  if (!move.valid()) return false;
  Move moves[MAX_MOVES];
  const int count = legalMoves(moves);
  for (int i = 0; i < count; ++i)
    if (moves[i] == move) return true;
  return false;
}

void Board::play(const Move& move) {
  const uint64_t fromBit = 1ULL << move.from();
  const uint64_t toBit = 1ULL << move.to();
  const bool wasKing = (kings & fromBit) != 0;
  pieces[side] = (pieces[side] & ~fromBit) | toBit;
  if (wasKing) {
    kings = (kings & ~fromBit) | toBit;
  } else if (toBit & PROMO_RANK[side]) {
    kings |= toBit;
  }
  if (move.capture) {
    pieces[side ^ 1] &= ~move.captured;
    kings &= ~move.captured;
  }
  if (move.capture || !wasKing)
    halfmove = 0;
  else if (halfmove < 255)
    ++halfmove;
  side = static_cast<Color>(side ^ 1);
}

int Board::count(const Color color) const { return popcount(pieces[color]); }

int Board::countKings(const Color color) const { return popcount(pieces[color] & kings); }

uint64_t Board::hash() const {
  uint64_t h = mix64(pieces[White]);
  h = mix64(h ^ pieces[Black]);
  h = mix64(h ^ kings);
  if (side == Black) h ^= 0xd6e8feb86659fd93ULL;
  return h;
}

namespace {
constexpr int WIN = 30000;
constexpr int INFINITE = 32000;
constexpr int MAX_PLY = 28;
constexpr int MAX_QPLY = 12;
constexpr int MOVE_STACK = 1536;
constexpr uint32_t TT_SIZE = 1u << 16;  // 65536 entries (~768 KB)
enum : uint8_t { TT_EXACT = 1, TT_LOWER = 2, TT_UPPER = 3 };

// Advancement bonus by distance from own back rank (0..7).
constexpr int MAN_ADVANCE[8] = {0, 4, 8, 14, 22, 34, 52, 0};

struct TTEntry {
  uint32_t key;
  int16_t score;
  int8_t depth;
  uint8_t flag;
  uint8_t from;
  uint8_t to;
  uint8_t len;
  uint8_t pad;
};

int evaluate(const Board& b) {
  const Color me = b.side;
  const Color opp = static_cast<Color>(me ^ 1);
  const uint64_t myAll = b.pieces[me];
  const uint64_t oppAll = b.pieces[opp];
  if (!myAll) return -WIN;
  if (!oppAll) return WIN;

  const uint64_t myKings = myAll & b.kings;
  const uint64_t oppKings = oppAll & b.kings;
  const uint64_t myMen = myAll & ~b.kings;
  const uint64_t oppMen = oppAll & ~b.kings;

  // In Italian draughts kings are unusually strong because men cannot capture them.
  const int myMenCount = popcount(myMen);
  const int oppMenCount = popcount(oppMen);
  const int myKingCount = popcount(myKings);
  const int oppKingCount = popcount(oppKings);

  const int myMat = myMenCount * 100 + myKingCount * 270;
  const int oppMat = oppMenCount * 100 + oppKingCount * 270;
  int score = myMat - oppMat;

  // Favor trading down when ahead in material.
  if (myMat != oppMat) score += (myMat - oppMat) * 35 / (myMat + oppMat + 100);

  const auto evalMen = [&](const uint64_t men, const Color c, const bool enemyHasMen) {
    int s = 0;
    for (uint64_t m = men; m; m &= m - 1) {
      const int sq = __builtin_ctzll(m);
      const int r = sq >> 3;
      const int f = sq & 7;
      const int adv = c == White ? r : 7 - r;
      s += MAN_ADVANCE[adv];
      const uint64_t bit = 1ULL << sq;
      if (bit & CENTER_MASK) s += 10;
      if (bit & EDGE_MASK) s += 4;
      // Back-rank guard prevents opponent promotions while opponent still has men.
      if (enemyHasMen && adv == 0) {
        s += (f >= 2 && f <= 5) ? 14 : 6;
      }
    }
    return s;
  };

  const auto evalKings = [&](const uint64_t k) {
    int s = 0;
    for (uint64_t m = k; m; m &= m - 1) {
      const uint64_t bit = m & -m;
      if (bit & CENTER_MASK) s += 16;
      if (bit & MAIN_DIAG) s += 10;
      if (bit & EDGE_MASK) s -= 10;
    }
    return s;
  };

  score += evalMen(myMen, me, oppMenCount > 0) - evalMen(oppMen, opp, myMenCount > 0);
  score += evalKings(myKings) - evalKings(oppKings);

  // Endgame: drive kings toward opponent pieces when ahead to convert wins.
  const int totalPieces = myMenCount + oppMenCount + myKingCount + oppKingCount;
  if (totalPieces <= 8 && myMat != oppMat) {
    const uint64_t strongKings = myMat > oppMat ? myKings : oppKings;
    const uint64_t weakAll = myMat > oppMat ? oppAll : myAll;
    int distSum = 0;
    int pairs = 0;
    for (uint64_t sk = strongKings; sk; sk &= sk - 1) {
      const int s1 = __builtin_ctzll(sk);
      const int r1 = s1 >> 3, f1 = s1 & 7;
      int minDist = 14;
      for (uint64_t wp = weakAll; wp; wp &= wp - 1) {
        const int s2 = __builtin_ctzll(wp);
        const int d = std::abs(r1 - (s2 >> 3)) + std::abs(f1 - (s2 & 7));
        if (d < minDist) minDist = d;
      }
      distSum += minDist;
      ++pairs;
    }
    if (pairs > 0) {
      const int bonus = (14 * pairs - distSum) * 4;
      score += myMat > oppMat ? bonus : -bonus;
    }
  }

  return score;
}

int16_t scoreMove(const Board& b, const Move& m, const uint8_t ttFrom, const uint8_t ttTo, const uint8_t ttLen) {
  if (m.from() == ttFrom && m.to() == ttTo && m.len == ttLen) return 10000;
  int s = 0;
  if (m.capture) s += 2000 + m.len * 100;
  const uint64_t fromBit = 1ULL << m.from();
  const uint64_t toBit = 1ULL << m.to();
  const bool isKing = (b.kings & fromBit) != 0;
  if (!isKing && (toBit & PROMO_RANK[b.side])) s += 800;
  if (toBit & CENTER_MASK) s += 40;
  if (isKing && (toBit & MAIN_DIAG)) s += 20;
  return static_cast<int16_t>(s);
}

// Allocated on the heap per search (~40 KB) so recursive negamax/quiesce frames
// stay tiny on ESP32-S3's 8 KB Arduino loopTask stack.
struct Search {
  Move stack[MOVE_STACK];
  int16_t scores[MOVE_STACK];
  ClockFn clock = nullptr;
  YieldFn yield = nullptr;
  TTEntry* tt = nullptr;
  uint32_t nodes = 0;
  uint32_t deadline = 0;
  bool timed = false;
  bool quiescence = true;
  bool aborted = false;

  ~Search() { delete[] tt; }

  void checkTime() {
    if ((++nodes & 1023u) == 0) {
      if (yield) yield();
      if (timed && clock && static_cast<int32_t>(clock() - deadline) >= 0) aborted = true;
    }
  }

  int quiesce(const Board& b, int alpha, const int beta, const int qply, const int sp) {
    checkTime();
    if (aborted) return 0;
    if (b.halfmove >= 80) return 0;
    if (!b.hasCapture() || qply >= MAX_QPLY || sp + MAX_MOVES > MOVE_STACK) return evaluate(b);

    const int count = b.legalMoves(stack + sp);
    if (count == 0) return -WIN + 100 + qply;

    int best = -INFINITE;
    Board next;
    for (int i = 0; i < count; ++i) {
      next = b;
      next.play(stack[sp + i]);
      const int score = -quiesce(next, -beta, -alpha, qply + 1, sp + count);
      if (aborted) return 0;
      if (score > best) best = score;
      if (score > alpha) alpha = score;
      if (alpha >= beta) return best;
    }
    return best;
  }

  int negamax(const Board& b, int depth, int alpha, int beta, const int ply, const int sp) {
    checkTime();
    if (aborted) return 0;
    if (b.halfmove >= 80) return 0;
    if (ply >= MAX_PLY || sp + MAX_MOVES > MOVE_STACK) return evaluate(b);

    const int origAlpha = alpha;
    const uint64_t hash = b.hash();
    uint8_t ttFrom = 255, ttTo = 255, ttLen = 0;

    if (tt) {
      const TTEntry& entry = tt[hash & (TT_SIZE - 1)];
      if (entry.flag && entry.key == static_cast<uint32_t>(hash >> 32)) {
        ttFrom = entry.from;
        ttTo = entry.to;
        ttLen = entry.len;
        if (entry.depth >= depth) {
          int ttScore = entry.score;
          if (ttScore > WIN - 200) ttScore -= ply;
          if (ttScore < -WIN + 200) ttScore += ply;
          if (entry.flag == TT_EXACT) return ttScore;
          if (entry.flag == TT_LOWER && ttScore > alpha) alpha = ttScore;
          if (entry.flag == TT_UPPER && ttScore < beta) beta = ttScore;
          if (alpha >= beta) return ttScore;
        }
      }
    }

    if (depth <= 0) {
      return quiescence ? quiesce(b, alpha, beta, 0, sp) : evaluate(b);
    }

    const int count = b.legalMoves(stack + sp);
    if (count == 0) return -WIN + ply;

    // Single forced capture: extend slightly without blowing up the tree.
    if (count == 1 && ply < MAX_PLY - 4 && stack[sp].capture) ++depth;

    for (int i = 0; i < count; ++i) {
      scores[sp + i] = scoreMove(b, stack[sp + i], ttFrom, ttTo, ttLen);
    }

    int best = -INFINITE;
    int bestIdx = sp;
    Board next;
    for (int i = 0; i < count; ++i) {
      int pick = i;
      for (int j = i + 1; j < count; ++j)
        if (scores[sp + j] > scores[sp + pick]) pick = j;
      if (pick != i) {
        std::swap(stack[sp + i], stack[sp + pick]);
        std::swap(scores[sp + i], scores[sp + pick]);
      }
      next = b;
      next.play(stack[sp + i]);
      const int score = -negamax(next, depth - 1, -beta, -alpha, ply + 1, sp + count);
      if (aborted) return 0;
      if (score > best) {
        best = score;
        bestIdx = sp + i;
      }
      if (score > alpha) alpha = score;
      if (alpha >= beta) break;
    }

    if (tt && !aborted) {
      TTEntry& entry = tt[hash & (TT_SIZE - 1)];
      if (!entry.flag || depth >= entry.depth) {
        int storeScore = best;
        if (storeScore > WIN - 200) storeScore += ply;
        if (storeScore < -WIN + 200) storeScore -= ply;
        entry.key = static_cast<uint32_t>(hash >> 32);
        entry.score = static_cast<int16_t>(storeScore);
        entry.depth = static_cast<int8_t>(depth);
        entry.flag = best <= origAlpha ? TT_UPPER : (best >= beta ? TT_LOWER : TT_EXACT);
        entry.from = stack[bestIdx].from();
        entry.to = stack[bestIdx].to();
        entry.len = stack[bestIdx].len;
      }
    }

    return best;
  }
};
}  // namespace

Move bestMove(const Board& board, const uint8_t level, const uint32_t seed, const ClockFn clock, const YieldFn yield) {
  std::unique_ptr<Search> search(new (std::nothrow) Search());
  if (!search) {
    Move fallback[MAX_MOVES];
    return board.legalMoves(fallback) > 0 ? fallback[0] : Move{};
  }

  const int count = board.legalMoves(search->stack);
  if (count == 0) return {};
  if (count == 1) return search->stack[0];

  uint32_t rng = seed | 1u;
  const auto nextRand = [&rng] {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
  };

  search->clock = clock;
  search->yield = yield;

  if (level >= 2) {
    // Hard: iterative deepening with transposition table for up to 8 s.
    constexpr uint32_t TIME_MS = 8000;
    search->tt = new (std::nothrow) TTEntry[TT_SIZE]();
    search->quiescence = true;
    const uint32_t start = clock ? clock() : 0;
    search->timed = clock != nullptr;
    search->deadline = start + TIME_MS;

    Move best = search->stack[0];
    Board after;
    for (int depth = 2; depth <= 18; ++depth) {
      int iterBest = 0;
      int iterScore = -INFINITE;
      for (int i = 0; i < count; ++i) {
        after = board;
        after.play(search->stack[i]);
        const int score = -search->negamax(after, depth - 1, -INFINITE, -iterScore, 1, count);
        if (search->aborted) break;
        if (score > iterScore) {
          iterScore = score;
          iterBest = i;
        }
      }
      if (search->aborted) break;
      best = search->stack[iterBest];
      // Search the best move first on the next iteration.
      for (int i = iterBest; i > 0; --i) search->stack[i] = search->stack[i - 1];
      search->stack[0] = best;
      if (iterScore >= WIN - 200 || iterScore <= -WIN + 200) break;
      if (clock && clock() - start > TIME_MS / 3) break;
    }

    return best;
  }

  // Easy (level 0): shallow search with random noise.
  // Medium (level 1): tactical depth 6 with quiescence and random tie-breaking.
  const int depth = level == 0 ? 2 : 6;
  search->quiescence = level >= 1;
  if (level == 1 && clock) {
    search->timed = true;
    search->deadline = clock() + 2500;
  }

  int bestIdx = 0;
  int bestScore = INT32_MIN;
  int rawBest = -INFINITE;
  Board after;
  for (int i = 0; i < count; ++i) {
    after = board;
    after.play(search->stack[i]);
    const int alpha = level == 0 ? -INFINITE : rawBest - 1;
    const int raw = -search->negamax(after, depth - 1, -INFINITE, -alpha, 1, count);
    if (search->aborted) break;
    const int score =
        level == 0 ? raw + static_cast<int>(nextRand() % 90) - 45 : raw * 4 + static_cast<int>(nextRand() % 4);
    if (raw > rawBest) rawBest = raw;
    if (score > bestScore) {
      bestScore = score;
      bestIdx = i;
    }
  }
  return search->stack[bestIdx];
}
}  // namespace checkers

using namespace checkers;

void CheckersGame::start(const Mode mode, const uint8_t level) {
  board_ = Board::initial();
  mode_ = mode;
  level_ = level < LEVELS ? level : LEVELS - 1;
  lastFrom_ = NO_SQUARE;
  lastTo_ = NO_SQUARE;
  history_[0] = board_.hash();
  historyCount_ = 1;
  undoCount_ = 0;
}

bool CheckersGame::play(const Move& move) {
  if (over() || !board_.isLegal(move)) return false;
  if (undoCount_ == undoSteps_.size()) {
    for (size_t i = 1; i < undoSteps_.size(); ++i) undoSteps_[i - 1] = undoSteps_[i];
    --undoCount_;
  }
  auto& step = undoSteps_[undoCount_++];
  step.board = board_;
  step.lastFrom = lastFrom_;
  step.lastTo = lastTo_;
  step.historyCount = historyCount_;

  board_.play(move);
  lastFrom_ = static_cast<int8_t>(move.from());
  lastTo_ = static_cast<int8_t>(move.to());

  if (board_.halfmove == 0) historyCount_ = 0;
  step.historyIndex = historyCount_;
  if (historyCount_ < HISTORY) {
    step.previousHistoryHash = history_[historyCount_];
    history_[historyCount_++] = board_.hash();
  }
  return true;
}

bool CheckersGame::undo() {
  if (!canUndo()) return false;
  const auto& step = undoSteps_[--undoCount_];
  board_ = step.board;
  lastFrom_ = step.lastFrom;
  lastTo_ = step.lastTo;
  historyCount_ = step.historyCount;
  if (step.historyIndex < HISTORY) history_[step.historyIndex] = step.previousHistoryHash;
  return true;
}

CheckersGame::Status CheckersGame::status() const {
  if (!board_.hasLegalMove()) {
    return board_.side == White ? Status::BlackWins : Status::WhiteWins;
  }
  if (board_.halfmove >= 80) return Status::Draw;
  int seen = 0;
  const uint64_t current = board_.hash();
  for (int i = 0; i < historyCount_; ++i) seen += history_[i] == current;
  return seen >= 3 ? Status::Draw : Status::Playing;
}

namespace {
constexpr uint8_t MAGIC[4] = {'C', 'H', 'K', '1'};

void put64(uint8_t* out, const uint64_t v) {
  for (int i = 0; i < 8; ++i) out[i] = static_cast<uint8_t>(v >> (8 * i));
}

uint64_t get64(const uint8_t* in) {
  uint64_t v = 0;
  for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(in[i]) << (8 * i);
  return v;
}

void put32(uint8_t* out, const uint32_t v) {
  for (int i = 0; i < 4; ++i) out[i] = static_cast<uint8_t>(v >> (8 * i));
}

uint32_t get32(const uint8_t* in) {
  uint32_t v = 0;
  for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(in[i]) << (8 * i);
  return v;
}

uint32_t fnv1a(const uint8_t* data, const size_t size) {
  uint32_t value = 2166136261u;
  for (size_t i = 0; i < size; ++i) {
    value ^= data[i];
    value *= 16777619u;
  }
  return value;
}

uint32_t recordChecksum(const std::array<uint8_t, CheckersGame::SAVE_BYTES>& record) {
  return fnv1a(record.data(), CheckersGame::CHECKSUM_AT) ^
         fnv1a(record.data() + CheckersGame::HISTORY_AT, CheckersGame::SAVE_BYTES - CheckersGame::HISTORY_AT);
}
}  // namespace

void CheckersGame::encode(std::array<uint8_t, SAVE_BYTES>& record) const {
  record.fill(0);
  memcpy(record.data(), MAGIC, 4);
  put64(record.data() + 4, board_.pieces[White]);
  put64(record.data() + 12, board_.pieces[Black]);
  put64(record.data() + 20, board_.kings);
  record[28] = static_cast<uint8_t>((static_cast<uint8_t>(board_.side) & 1) | ((static_cast<uint8_t>(mode_) & 1) << 1) |
                                    ((level_ & 3) << 2));
  record[29] = board_.halfmove;
  record[30] = historyCount_;
  record[31] = static_cast<uint8_t>(lastFrom_);
  record[32] = static_cast<uint8_t>(lastTo_);
  for (size_t i = 0; i < HISTORY; ++i) put64(record.data() + HISTORY_AT + i * 8, history_[i]);
  put32(record.data() + CHECKSUM_AT, recordChecksum(record));
}

bool CheckersGame::decode(const std::array<uint8_t, SAVE_BYTES>& record) {
  undoCount_ = 0;
  if (memcmp(record.data(), MAGIC, 4) != 0) return false;
  if (get32(record.data() + CHECKSUM_AT) != recordChecksum(record)) return false;

  const uint64_t white = get64(record.data() + 4);
  const uint64_t black = get64(record.data() + 12);
  const uint64_t kings = get64(record.data() + 20);
  if ((white & black) != 0) return false;
  if (((white | black) & ~DARK_SQUARES) != 0) return false;
  if ((kings & ~(white | black)) != 0) return false;
  if (popcount(white) > 12 || popcount(black) > 12) return false;

  const uint8_t flags = record[28];
  const uint8_t side = flags & 1;
  const uint8_t mode = (flags >> 1) & 1;
  const uint8_t level = (flags >> 2) & 3;
  const uint8_t halfmove = record[29];
  const uint8_t histCount = record[30];
  const int8_t lastFrom = static_cast<int8_t>(record[31]);
  const int8_t lastTo = static_cast<int8_t>(record[32]);
  if (level >= LEVELS || histCount < 1 || histCount > HISTORY) return false;
  if (lastFrom < NO_SQUARE || lastFrom > 63 || lastTo < NO_SQUARE || lastTo > 63) return false;

  board_.pieces[White] = white;
  board_.pieces[Black] = black;
  board_.kings = kings;
  board_.side = side ? Black : White;
  board_.halfmove = halfmove;
  mode_ = static_cast<Mode>(mode);
  level_ = level;
  historyCount_ = histCount;
  lastFrom_ = lastFrom;
  lastTo_ = lastTo;
  for (size_t i = 0; i < HISTORY; ++i) history_[i] = get64(record.data() + HISTORY_AT + i * 8);
  return true;
}
