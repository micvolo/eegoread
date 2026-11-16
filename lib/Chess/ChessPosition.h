#pragma once

#include <cstdint>

// Classic chess rules on a 64-square mailbox. Square 0 is a1, 63 is h8.
namespace chess {

enum Kind : uint8_t { None = 0, King, Queen, Rook, Bishop, Knight, Pawn };
enum Color : uint8_t { White = 0, Black = 1 };

constexpr uint8_t makePiece(Color color, Kind kind) { return static_cast<uint8_t>(kind | (color << 3)); }
constexpr Kind kindOf(uint8_t piece) { return static_cast<Kind>(piece & 7); }
constexpr Color colorOf(uint8_t piece) { return static_cast<Color>(piece >> 3); }
constexpr Color opponent(Color color) { return color == White ? Black : White; }

// from | to << 6 | promotion kind << 12. Zero is never a legal move.
using Move = uint16_t;
constexpr Move NO_MOVE = 0;
constexpr Move makeMove(int from, int to, Kind promotion = None) {
  return static_cast<Move>(from | (to << 6) | (promotion << 12));
}
constexpr int moveFrom(Move move) { return move & 63; }
constexpr int moveTo(Move move) { return (move >> 6) & 63; }
constexpr Kind movePromotion(Move move) { return static_cast<Kind>((move >> 12) & 7); }

constexpr uint8_t NO_SQUARE = 64;
constexpr int MAX_MOVES = 256;  // above the 218 legal-move maximum

struct Undo {
  uint8_t captured;
  uint8_t castling;
  uint8_t ep;
  uint8_t halfmove;
};

struct Position {
  uint8_t board[64]{};
  Color side = White;
  uint8_t castling = 0;  // 1 white short, 2 white long, 4 black short, 8 black long
  uint8_t ep = NO_SQUARE;
  uint8_t halfmove = 0;
  uint16_t fullmove = 1;

  void reset();
  bool attacked(int square, Color by) const;
  int kingSquare(Color color) const;
  bool inCheck(Color color) const { return attacked(kingSquare(color), opponent(color)); }
  // Pseudo-legal moves; the king may be left in check. out holds MAX_MOVES.
  int pseudoMoves(Move* out, bool tacticalOnly = false) const;
  int legalMoves(Move* out) const;
  bool isLegal(Move move) const;
  Undo make(Move move);
  void unmake(Move move, const Undo& undo);
  uint64_t hash() const;
  // Algebraic notation with English piece initials; move must be legal.
  static constexpr int NOTATION_BYTES = 12;
  void formatMove(Move move, char* out) const;
};

}  // namespace chess
