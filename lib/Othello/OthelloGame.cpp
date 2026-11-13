#include "OthelloGame.h"

#include <cstring>

namespace othello {
namespace {
constexpr uint64_t NOT_A = 0xfefefefefefefefeULL;  // clears file a after a shift east
constexpr uint64_t NOT_H = 0x7f7f7f7f7f7f7f7fULL;  // clears file h after a shift west

// Shifts in one of the eight directions, dropping discs that wrap around.
inline uint64_t shift(const uint64_t b, const int dir) {
  switch (dir) {
    case 0: return b << 8;             // north
    case 1: return b >> 8;             // south
    case 2: return (b << 1) & NOT_A;   // east
    case 3: return (b >> 1) & NOT_H;   // west
    case 4: return (b << 9) & NOT_A;   // north-east
    case 5: return (b << 7) & NOT_H;   // north-west
    case 6: return (b >> 7) & NOT_A;   // south-east
    default: return (b >> 9) & NOT_H;  // south-west
  }
}

inline int popcount(const uint64_t b) { return __builtin_popcountll(b); }
}  // namespace

Board Board::initial() {
  Board board;
  // d4 and e5 white, d5 and e4 black.
  board.discs[White] = (1ULL << 27) | (1ULL << 36);
  board.discs[Black] = (1ULL << 28) | (1ULL << 35);
  board.side = Black;
  return board;
}

uint64_t Board::legalMoves() const {
  const uint64_t own = discs[side], other = discs[side ^ 1], empty = ~(own | other);
  uint64_t moves = 0;
  for (int dir = 0; dir < 8; ++dir) {
    uint64_t run = shift(own, dir) & other;
    for (int i = 0; i < 5; ++i) run |= shift(run, dir) & other;
    moves |= shift(run, dir) & empty;
  }
  return moves;
}

uint64_t Board::flips(const int square) const {
  if (square < 0 || square > 63) return 0;
  const uint64_t at = 1ULL << square;
  const uint64_t own = discs[side], other = discs[side ^ 1];
  if ((own | other) & at) return 0;
  uint64_t flipped = 0;
  for (int dir = 0; dir < 8; ++dir) {
    uint64_t run = 0, next = shift(at, dir);
    while (next & other) {
      run |= next;
      next = shift(next, dir);
    }
    if (next & own) flipped |= run;
  }
  return flipped;
}

void Board::play(const int square) {
  if (square >= 0) {
    const uint64_t flipped = flips(square);
    discs[side] |= flipped | (1ULL << square);
    discs[side ^ 1] &= ~flipped;
  }
  side = static_cast<Color>(side ^ 1);
}

int Board::count(const Color color) const { return popcount(discs[color]); }

namespace {
// Classic square weights: corners are prized, squares next to them are risky.
constexpr int16_t WEIGHTS[64] = {
    100, -20, 10, 5,  5,  10, -20, 100,  //
    -20, -50, -2, -2, -2, -2, -50, -20,  //
    10,  -2,  1,  1,  1,  1,  -2,  10,   //
    5,   -2,  1,  0,  0,  1,  -2,  5,    //
    5,   -2,  1,  0,  0,  1,  -2,  5,    //
    10,  -2,  1,  1,  1,  1,  -2,  10,   //
    -20, -50, -2, -2, -2, -2, -50, -20,  //
    100, -20, 10, 5,  5,  10, -20, 100,
};
constexpr uint64_t CORNERS = 0x8100000000000081ULL;
constexpr uint64_t X_C_SQUARES = 0x42C300000000C342ULL;  // squares next to corners
constexpr int WIN = 100000;

// Squares next to each corner (C, C, X), used to forgive them once the corner is taken.
constexpr int CORNER_SQ[4] = {0, 7, 56, 63};
constexpr int NEAR[4][3] = {{1, 8, 9}, {6, 15, 14}, {57, 48, 49}, {62, 55, 54}};

uint64_t frontier(const uint64_t discs, const uint64_t empty) {
  uint64_t near = 0;
  for (int dir = 0; dir < 8; ++dir) near |= shift(empty, dir);
  return discs & near;
}

struct Search {
  ClockFn clock;
  YieldFn yield;
  uint32_t nodes = 0;
  uint32_t seed;
  uint8_t level;
  uint32_t deadline = 0;
  bool timed = false;
  bool aborted = false;

  int evaluate(const Board& b) const {
    const Color me = b.side, them = static_cast<Color>(b.side ^ 1);
    int score = 0;
    for (uint64_t m = b.discs[me]; m; m &= m - 1) score += WEIGHTS[__builtin_ctzll(m)];
    for (uint64_t m = b.discs[them]; m; m &= m - 1) score -= WEIGHTS[__builtin_ctzll(m)];
    if (level == 0) return score;
    // Beyond the easiest level, mobility matters: keep options, take the opponent's away.
    Board opp = b;
    opp.side = them;
    const int myMoves = popcount(b.legalMoves()), theirMoves = popcount(opp.legalMoves());
    if (level == 1) return score + 8 * (myMoves - theirMoves);
    // Hard: corner-aware square values, mobility and frontier discs.
    const uint64_t all = b.discs[0] | b.discs[1];
    for (int c = 0; c < 4; ++c) {
      if (!(all & (1ULL << CORNER_SQ[c]))) continue;
      for (const int sq : NEAR[c]) {
        const int w = -WEIGHTS[sq];  // undo the danger penalty: the corner is settled
        if (b.discs[me] & (1ULL << sq)) score += w;
        if (b.discs[them] & (1ULL << sq)) score -= w;
      }
    }
    score += 12 * (myMoves - theirMoves);
    const uint64_t empty = ~all;
    score -= 4 * (popcount(frontier(b.discs[me], empty)) - popcount(frontier(b.discs[them], empty)));
    return score;
  }

  int finalScore(const Board& b) const {
    const int diff = b.count(b.side) - b.count(static_cast<Color>(b.side ^ 1));
    return diff > 0 ? WIN + diff : diff < 0 ? -WIN + diff : 0;
  }

  int negamax(const Board& b, const int depth, int alpha, const int beta, const bool passed) {
    if ((++nodes & 1023) == 0) {
      if (yield) yield();
      if (timed && static_cast<int32_t>(clock() - deadline) >= 0) aborted = true;
    }
    if (aborted) return 0;
    uint64_t moves = b.legalMoves();
    if (!moves) {
      if (passed) return finalScore(b);
      Board next = b;
      next.play(PASS);
      return -negamax(next, depth, -beta, -alpha, true);
    }
    if (depth == 0) return evaluate(b);
    // Corners first, squares next to corners last, for better pruning.
    int best = -WIN * 2;
    const uint64_t groups[3] = {moves & CORNERS, moves & ~CORNERS & ~X_C_SQUARES, moves & X_C_SQUARES};
    for (const uint64_t group : groups) {
      for (uint64_t set = group; set; set &= set - 1) {
        Board next = b;
        next.play(__builtin_ctzll(set));
        const int score = -negamax(next, depth - 1, -beta, -alpha, false);
        if (aborted) return 0;
        if (score > best) best = score;
        if (score > alpha) alpha = score;
        if (alpha >= beta) return best;
      }
    }
    return best;
  }
};
}  // namespace

int bestMove(const Board& board, const uint8_t level, const uint32_t seed, const ClockFn clock, const YieldFn yield) {
  const uint64_t moves = board.legalMoves();
  if (!moves) return PASS;
  if (popcount(moves) == 1) return __builtin_ctzll(moves);
  Search search{clock, yield, 0, seed, level};
  const int empties = 64 - popcount(board.discs[0] | board.discs[1]);
  uint32_t random = seed | 1;
  const auto next = [&random] {
    random ^= random << 13;
    random ^= random >> 17;
    random ^= random << 5;
    return random;
  };

  if (level >= 2) {
    // Hard: iterative deepening for up to 10 s; reaching the last empty square
    // solves the endgame exactly.
    constexpr uint32_t TIME_MS = 10000;
    const uint32_t start = clock();
    search.timed = true;
    search.deadline = start + TIME_MS;
    int order[32], count = 0;
    for (uint64_t set = moves; set; set &= set - 1) order[count++] = __builtin_ctzll(set);
    int best = order[0];
    for (int depth = 2; depth <= empties; ++depth) {
      int iterationBest = -1, iterationScore = -WIN * 3;
      for (int i = 0; i < count; ++i) {
        Board after = board;
        after.play(order[i]);
        // Later moves only need to prove they beat the best so far.
        const int score = -search.negamax(after, depth - 1, -WIN * 3, -iterationScore, false);
        if (search.aborted) break;
        if (score > iterationScore) {
          iterationScore = score;
          iterationBest = i;
        }
      }
      if (search.aborted) break;
      best = order[iterationBest];
      // Search the best move first next time.
      for (int i = iterationBest; i > 0; --i) order[i] = order[i - 1];
      order[0] = best;
      if (iterationScore >= WIN || iterationScore <= -WIN) break;  // result already proven
      if (clock() - start > TIME_MS / 3) break;
    }
    return best;
  }

  static constexpr int DEPTH[] = {1, 4};
  int depth = DEPTH[level];
  // Medium plays the last eight squares perfectly.
  if (level == 1 && empties <= 8) depth = empties;
  int best = __builtin_ctzll(moves), bestScore = INT32_MIN, rawBest = -WIN * 3;  // lost positions still move
  for (uint64_t set = moves; set; set &= set - 1) {
    const int square = __builtin_ctzll(set);
    Board after = board;
    after.play(square);
    // Moves worse than the best so far only need a bound; the easy level scores all.
    const int alpha = level == 0 ? -WIN * 3 : rawBest - 1;
    const int raw = -search.negamax(after, depth - 1, -WIN * 3, -alpha, false);
    // Easy adds noise so it stays beatable; medium breaks ties at random.
    const int score = level == 0 ? raw + static_cast<int>(next() % 60) : raw * 4 + static_cast<int>(next() % 4);
    if (raw > rawBest) rawBest = raw;
    if (score > bestScore) {
      bestScore = score;
      best = square;
    }
  }
  return best;
}
}  // namespace othello

using namespace othello;

void OthelloGame::start(const Mode mode, const uint8_t level) {
  mode_ = mode;
  level_ = level < LEVELS ? level : LEVELS - 1;
  count_ = 1;
  boards_[0] = Board::initial();
  last_[0] = PASS;
  passed_[0] = false;
}

bool OthelloGame::play(const int square) {
  if (count_ >= MAX_PLIES || square < 0 || square > 63 || !(board().legalMoves() & (1ULL << square))) return false;
  Board next = board();
  next.play(square);
  bool passed = false;
  if (!next.legalMoves()) {
    Board other = next;
    other.play(PASS);
    if (other.legalMoves()) {
      next = other;
      passed = true;
    }
  }
  boards_[count_] = next;
  last_[count_] = static_cast<int8_t>(square);
  passed_[count_] = passed;
  ++count_;
  return true;
}

bool OthelloGame::canUndo() const { return count_ > 1; }

void OthelloGame::undo() {
  if (!canUndo()) return;
  --count_;
  // In single-player games, go back to the human's previous turn.
  while (mode_ == Mode::OnePlayer && count_ > 1 && board().side != Black) --count_;
}

namespace {
constexpr uint8_t MAGIC[4] = {'O', 'T', 'H', '1'};
void put64(uint8_t* out, uint64_t v) {
  for (int i = 0; i < 8; ++i) out[i] = static_cast<uint8_t>(v >> (8 * i));
}
uint64_t get64(const uint8_t* in) {
  uint64_t v = 0;
  for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(in[i]) << (8 * i);
  return v;
}
}  // namespace

void OthelloGame::encode(std::array<uint8_t, SAVE_BYTES>& record) const {
  record.fill(0);
  memcpy(record.data(), MAGIC, 4);
  record[4] = static_cast<uint8_t>(mode_);
  record[5] = level_;
  record[6] = count_;
  for (size_t i = 0; i < count_; ++i) {
    uint8_t* entry = record.data() + 8 + i * ENTRY_BYTES;
    put64(entry, boards_[i].discs[Black]);
    put64(entry + 8, boards_[i].discs[White]);
    entry[16] = static_cast<uint8_t>(boards_[i].side) | (passed_[i] ? 2 : 0);
    entry[17] = static_cast<uint8_t>(last_[i]);
  }
}

bool OthelloGame::decode(const std::array<uint8_t, SAVE_BYTES>& record) {
  if (memcmp(record.data(), MAGIC, 4) != 0 || record[4] > 1 || record[5] > 3 || record[6] < 1 ||
      record[6] > MAX_PLIES)
    return false;
  mode_ = static_cast<Mode>(record[4]);
  level_ = record[5] < LEVELS ? record[5] : LEVELS - 1;  // four-level saves: expert -> hard
  count_ = record[6];
  for (size_t i = 0; i < count_; ++i) {
    const uint8_t* entry = record.data() + 8 + i * ENTRY_BYTES;
    boards_[i].discs[Black] = get64(entry);
    boards_[i].discs[White] = get64(entry + 8);
    if (boards_[i].discs[Black] & boards_[i].discs[White]) return false;
    boards_[i].side = static_cast<Color>(entry[16] & 1);
    passed_[i] = entry[16] & 2;
    last_[i] = static_cast<int8_t>(entry[17]);
    if (last_[i] < PASS || last_[i] > 63) return false;
  }
  return true;
}
