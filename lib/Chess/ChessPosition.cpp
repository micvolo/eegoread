#include "ChessPosition.h"

#include <initializer_list>

namespace chess {
namespace {
constexpr int8_t KNIGHT[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
constexpr int8_t KING[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};
constexpr int8_t ORTHOGONAL[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
constexpr int8_t DIAGONAL[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
constexpr Kind BACK_RANK[8] = {Rook, Knight, Bishop, Queen, King, Bishop, Knight, Rook};

int step(int square, int file, int rank) {
  const int f = (square & 7) + file;
  const int r = (square >> 3) + rank;
  return f < 0 || f > 7 || r < 0 || r > 7 ? -1 : r * 8 + f;
}

// Rights kept when a move touches the square (king or rook origin, rook capture).
uint8_t castlingMask(int square) {
  switch (square) {
    case 0:
      return static_cast<uint8_t>(~2);
    case 4:
      return static_cast<uint8_t>(~3);
    case 7:
      return static_cast<uint8_t>(~1);
    case 56:
      return static_cast<uint8_t>(~8);
    case 60:
      return static_cast<uint8_t>(~12);
    case 63:
      return static_cast<uint8_t>(~4);
    default:
      return 0xFF;
  }
}
}  // namespace

void Position::reset() {
  for (auto& square : board) square = 0;
  for (int file = 0; file < 8; ++file) {
    board[file] = makePiece(White, BACK_RANK[file]);
    board[8 + file] = makePiece(White, Pawn);
    board[48 + file] = makePiece(Black, Pawn);
    board[56 + file] = makePiece(Black, BACK_RANK[file]);
  }
  side = White;
  castling = 15;
  ep = NO_SQUARE;
  halfmove = 0;
  fullmove = 1;
}

bool Position::attacked(const int square, const Color by) const {
  if (square < 0) return false;
  const int pawnRank = by == White ? -1 : 1;
  for (const int file : {-1, 1}) {
    const int from = step(square, file, pawnRank);
    if (from >= 0 && board[from] == makePiece(by, Pawn)) return true;
  }
  for (const auto& d : KNIGHT) {
    const int from = step(square, d[0], d[1]);
    if (from >= 0 && board[from] == makePiece(by, Knight)) return true;
  }
  for (const auto& d : KING) {
    const int from = step(square, d[0], d[1]);
    if (from >= 0 && board[from] == makePiece(by, King)) return true;
  }
  for (const auto& d : ORTHOGONAL) {
    for (int from = step(square, d[0], d[1]); from >= 0; from = step(from, d[0], d[1])) {
      if (!board[from]) continue;
      if (board[from] == makePiece(by, Rook) || board[from] == makePiece(by, Queen)) return true;
      break;
    }
  }
  for (const auto& d : DIAGONAL) {
    for (int from = step(square, d[0], d[1]); from >= 0; from = step(from, d[0], d[1])) {
      if (!board[from]) continue;
      if (board[from] == makePiece(by, Bishop) || board[from] == makePiece(by, Queen)) return true;
      break;
    }
  }
  return false;
}

int Position::kingSquare(const Color color) const {
  for (int square = 0; square < 64; ++square)
    if (board[square] == makePiece(color, King)) return square;
  return -1;
}

int Position::pseudoMoves(Move* out, const bool tacticalOnly) const {
  int count = 0;
  const auto add = [&](int from, int to) {
    if (tacticalOnly && !board[to]) return;
    out[count++] = makeMove(from, to);
  };
  for (int from = 0; from < 64; ++from) {
    const uint8_t piece = board[from];
    if (!piece || colorOf(piece) != side) continue;
    switch (kindOf(piece)) {
      case Pawn: {
        const int forward = side == White ? 1 : -1;
        const int lastRank = side == White ? 7 : 0;
        const auto addPawn = [&](int to) {
          if (to >> 3 == lastRank) {
            for (const Kind kind : {Queen, Knight, Rook, Bishop}) out[count++] = makeMove(from, to, kind);
          } else if (!tacticalOnly || board[to] || to == ep) {
            out[count++] = makeMove(from, to);
          }
        };
        const int one = step(from, 0, forward);
        if (one >= 0 && !board[one]) {
          addPawn(one);
          const int startRank = side == White ? 1 : 6;
          const int two = step(one, 0, forward);
          if (!tacticalOnly && from >> 3 == startRank && !board[two]) out[count++] = makeMove(from, two);
        }
        for (const int file : {-1, 1}) {
          const int to = step(from, file, forward);
          if (to < 0) continue;
          if ((board[to] && colorOf(board[to]) != side) || to == ep) addPawn(to);
        }
        break;
      }
      case Knight:
      case King: {
        const auto& deltas = kindOf(piece) == Knight ? KNIGHT : KING;
        for (const auto& d : deltas) {
          const int to = step(from, d[0], d[1]);
          if (to >= 0 && (!board[to] || colorOf(board[to]) != side)) add(from, to);
        }
        break;
      }
      default: {
        const Kind kind = kindOf(piece);
        for (int set = 0; set < 2; ++set) {
          if ((set == 0 && kind == Bishop) || (set == 1 && kind == Rook)) continue;
          const auto& deltas = set == 0 ? ORTHOGONAL : DIAGONAL;
          for (const auto& d : deltas) {
            for (int to = step(from, d[0], d[1]); to >= 0; to = step(to, d[0], d[1])) {
              if (board[to] && colorOf(board[to]) == side) break;
              add(from, to);
              if (board[to]) break;
            }
          }
        }
        break;
      }
    }
  }
  if (tacticalOnly) return count;
  const int home = side == White ? 4 : 60;
  const Color enemy = opponent(side);
  const uint8_t shortRight = side == White ? 1 : 4;
  const uint8_t longRight = side == White ? 2 : 8;
  if (board[home] == makePiece(side, King) && (castling & (shortRight | longRight)) && !attacked(home, enemy)) {
    if ((castling & shortRight) && board[home + 3] == makePiece(side, Rook) && !board[home + 1] && !board[home + 2] &&
        !attacked(home + 1, enemy) && !attacked(home + 2, enemy))
      out[count++] = makeMove(home, home + 2);
    if ((castling & longRight) && board[home - 4] == makePiece(side, Rook) && !board[home - 1] && !board[home - 2] &&
        !board[home - 3] && !attacked(home - 1, enemy) && !attacked(home - 2, enemy))
      out[count++] = makeMove(home, home - 2);
  }
  return count;
}

int Position::legalMoves(Move* out) const {
  Position scratch = *this;
  const int pseudo = pseudoMoves(out);
  int count = 0;
  for (int i = 0; i < pseudo; ++i) {
    const Undo undo = scratch.make(out[i]);
    if (!scratch.inCheck(side)) out[count++] = out[i];
    scratch.unmake(out[i], undo);
  }
  return count;
}

bool Position::isLegal(const Move move) const {
  Move moves[MAX_MOVES];
  const int count = legalMoves(moves);
  for (int i = 0; i < count; ++i)
    if (moves[i] == move) return true;
  return false;
}

Undo Position::make(const Move move) {
  const int from = moveFrom(move), to = moveTo(move);
  const uint8_t piece = board[from];
  const Kind kind = kindOf(piece);
  Undo undo{board[to], castling, ep, halfmove};
  ++halfmove;
  if (kind == Pawn || board[to]) halfmove = 0;
  if (kind == Pawn && to == ep && (from & 7) != (to & 7)) {
    const int captured = to + (side == White ? -8 : 8);
    undo.captured = board[captured];
    board[captured] = 0;
  }
  board[to] = movePromotion(move) ? makePiece(side, movePromotion(move)) : piece;
  board[from] = 0;
  if (kind == King && to - from == 2) {
    board[from + 1] = board[from + 3];
    board[from + 3] = 0;
  } else if (kind == King && from - to == 2) {
    board[from - 1] = board[from - 4];
    board[from - 4] = 0;
  }
  ep = kind == Pawn && (to - from == 16 || from - to == 16) ? static_cast<uint8_t>((from + to) / 2) : NO_SQUARE;
  castling &= castlingMask(from) & castlingMask(to);
  if (side == Black) ++fullmove;
  side = opponent(side);
  return undo;
}

void Position::unmake(const Move move, const Undo& undo) {
  side = opponent(side);
  if (side == Black) --fullmove;
  const int from = moveFrom(move), to = moveTo(move);
  const uint8_t piece = movePromotion(move) ? makePiece(side, Pawn) : board[to];
  const Kind kind = kindOf(piece);
  board[from] = piece;
  if (kind == Pawn && to == undo.ep && (from & 7) != (to & 7)) {
    board[to] = 0;
    board[to + (side == White ? -8 : 8)] = undo.captured;
  } else {
    board[to] = undo.captured;
  }
  if (kind == King && to - from == 2) {
    board[from + 3] = board[from + 1];
    board[from + 1] = 0;
  } else if (kind == King && from - to == 2) {
    board[from - 4] = board[from - 1];
    board[from - 1] = 0;
  }
  castling = undo.castling;
  ep = undo.ep;
  halfmove = undo.halfmove;
}

uint64_t Position::hash() const {
  uint64_t value = 0xcbf29ce484222325ull;
  const auto mix = [&value](uint8_t byte) {
    value ^= byte;
    value *= 0x100000001b3ull;
  };
  for (const uint8_t square : board) mix(square);
  mix(side);
  mix(castling);
  uint8_t repetitionEp = NO_SQUARE;
  const int back = side == White ? -1 : 1;
  if (ep < NO_SQUARE && (ep >> 3) == (side == White ? 5 : 2) && !board[ep] &&
      board[ep + back * 8] == makePiece(opponent(side), Pawn)) {
    for (const int file : {-1, 1}) {
      const int from = step(ep, file, back);
      if (from < 0 || board[from] != makePiece(side, Pawn)) continue;
      Position scratch = *this;
      scratch.make(makeMove(from, ep));
      if (!scratch.inCheck(side)) {
        repetitionEp = ep;
        break;
      }
    }
  }
  mix(repetitionEp);
  return value;
}

}  // namespace chess

void chess::Position::formatMove(const Move move, char* out) const {
  const int from = moveFrom(move), to = moveTo(move);
  const Kind kind = kindOf(board[from]);
  constexpr char PIECES[] = " KQRBNP";
  char* at = out;
  if (kind == King && (to - from == 2 || from - to == 2)) {
    *at++ = 'O';
    *at++ = '-';
    *at++ = 'O';
    if (to < from) {
      *at++ = '-';
      *at++ = 'O';
    }
  } else {
    const bool capture = board[to] || (kind == Pawn && to == ep && (from & 7) != (to & 7));
    if (kind != Pawn) {
      *at++ = PIECES[kind];
      Move moves[MAX_MOVES];
      const int count = legalMoves(moves);
      bool ambiguous = false, sameFile = false, sameRank = false;
      for (int i = 0; i < count; ++i) {
        const int other = moveFrom(moves[i]);
        if (other == from || moveTo(moves[i]) != to || board[other] != board[from]) continue;
        ambiguous = true;
        sameFile |= (other & 7) == (from & 7);
        sameRank |= (other >> 3) == (from >> 3);
      }
      if (ambiguous) {
        if (!sameFile || sameRank) *at++ = 'a' + (from & 7);
        if (sameFile) *at++ = '1' + (from >> 3);
      }
    } else if (capture) {
      *at++ = 'a' + (from & 7);
    }
    if (capture) *at++ = 'x';
    *at++ = 'a' + (to & 7);
    *at++ = '1' + (to >> 3);
    if (movePromotion(move)) {
      *at++ = '=';
      *at++ = PIECES[movePromotion(move)];
    }
  }
  Position after = *this;
  after.make(move);
  if (after.inCheck(after.side)) {
    Move replies[MAX_MOVES];
    *at++ = after.legalMoves(replies) ? '+' : '#';
  }
  *at = '\0';
}
