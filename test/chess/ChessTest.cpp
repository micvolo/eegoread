#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "ChessEngine.h"
#include "ChessGame.h"

using namespace chess;

namespace {
int failures = 0;
#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                \
    }                                                            \
  } while (0)

Position fromFen(const char* fen) {
  Position position{};
  int rank = 7, file = 0;
  const char* c = fen;
  for (; *c && *c != ' '; ++c) {
    if (*c == '/') {
      --rank;
      file = 0;
    } else if (*c >= '1' && *c <= '8') {
      file += *c - '0';
    } else {
      const char* kinds = "kqrbnp";
      const char lower = static_cast<char>(*c | 0x20);
      const Kind kind = static_cast<Kind>(std::strchr(kinds, lower) - kinds + 1);
      position.board[rank * 8 + file++] = makePiece(*c == lower ? Black : White, kind);
    }
  }
  position.side = *++c == 'w' ? White : Black;
  c += 2;
  position.castling = 0;
  for (; *c && *c != ' '; ++c) {
    if (*c == 'K') position.castling |= 1;
    if (*c == 'Q') position.castling |= 2;
    if (*c == 'k') position.castling |= 4;
    if (*c == 'q') position.castling |= 8;
  }
  ++c;
  position.ep = *c == '-' ? NO_SQUARE : static_cast<uint8_t>((c[1] - '1') * 8 + (c[0] - 'a'));
  return position;
}

uint64_t perft(Position& position, int depth) {
  Move moves[MAX_MOVES];
  const int count = position.legalMoves(moves);
  if (depth == 1) return static_cast<uint64_t>(count);
  uint64_t total = 0;
  for (int i = 0; i < count; ++i) {
    const Undo undo = position.make(moves[i]);
    total += perft(position, depth - 1);
    position.unmake(moves[i], undo);
  }
  return total;
}

int square(const char* name) { return (name[1] - '1') * 8 + (name[0] - 'a'); }
Move move(const char* from, const char* to, Kind promotion = None) {
  return makeMove(square(from), square(to), promotion);
}

uint32_t fakeTime = 0;
uint32_t fakeClock() { return fakeTime++; }  // advances one tick per check
uint32_t realClock() {
  using namespace std::chrono;
  return static_cast<uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

void testPerft() {
  struct Case {
    const char* fen;
    int depth;
    uint64_t nodes;
  } cases[] = {
      {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 4, 197281},
      {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862},
      {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624},
      {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333},
      {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379},
  };
  for (const auto& c : cases) {
    Position position = fromFen(c.fen);
    const uint64_t nodes = perft(position, c.depth);
    if (nodes != c.nodes)
      std::printf("perft %s: %llu != %llu\n", c.fen, (unsigned long long)nodes, (unsigned long long)c.nodes);
    CHECK(nodes == c.nodes);
  }
}

void testOutcomes() {
  ChessGame game;
  game.start(ChessGame::Mode::TwoPlayers, 0);
  CHECK(game.play(move("f2", "f3")));
  CHECK(!game.play(move("f3", "f5")));  // illegal moves change nothing
  CHECK(game.play(move("e7", "e5")));
  CHECK(game.play(move("g2", "g4")));
  CHECK(game.play(move("d8", "h4")));
  CHECK(game.status() == ChessGame::Status::Checkmate);
  CHECK(!game.play(move("a2", "a3")));

  game.start(ChessGame::Mode::TwoPlayers, 0);
  for (int round = 0; round < 2; ++round) {
    CHECK(game.play(move("g1", "f3")));
    CHECK(game.play(move("g8", "f6")));
    CHECK(game.play(move("f3", "g1")));
    CHECK(game.play(move("f6", "g8")));
  }
  CHECK(game.status() == ChessGame::Status::Repetition);

  Position stalemate = fromFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
  Move moves[MAX_MOVES];
  CHECK(stalemate.legalMoves(moves) == 0 && !stalemate.inCheck(Black));
}

void testSpecialMoves() {
  Position position = fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
  CHECK(position.isLegal(move("e1", "g1")));
  CHECK(position.isLegal(move("e1", "c1")));
  Undo undo = position.make(move("e1", "g1"));
  CHECK(position.board[square("f1")] == makePiece(White, Rook) && !position.board[square("h1")]);
  CHECK(position.castling == 12);
  position.unmake(move("e1", "g1"), undo);
  CHECK(position.board[square("h1")] == makePiece(White, Rook) && position.castling == 15);

  // No castling through an attacked square.
  position = fromFen("r3k2r/8/8/8/8/8/5r2/R3K2R w KQkq - 0 1");
  CHECK(!position.isLegal(move("e1", "g1")));

  position = fromFen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
  CHECK(position.isLegal(move("e5", "d6")));
  undo = position.make(move("e5", "d6"));
  CHECK(!position.board[square("d5")]);
  position.unmake(move("e5", "d6"), undo);
  CHECK(position.board[square("d5")] == makePiece(Black, Pawn));

  position = fromFen("4k3/1P6/8/8/8/8/8/4K3 w - - 0 1");
  CHECK(position.isLegal(move("b7", "b8", Knight)));
  CHECK(!position.isLegal(move("b7", "b8")));
}

void testSave() {
  ChessGame game;
  game.start(ChessGame::Mode::OnePlayer, 2);
  game.play(move("e2", "e4"));
  game.play(move("c7", "c5"));
  std::array<uint8_t, ChessGame::SAVE_BYTES> record{};
  game.encode(record);
  ChessGame loaded;
  CHECK(loaded.decode(record));
  CHECK(loaded.position().hash() == game.position().hash());
  CHECK(loaded.level() == 2 && loaded.mode() == ChessGame::Mode::OnePlayer);
  CHECK(loaded.lastMove() == move("c7", "c5"));
  record[20] ^= 1;
  CHECK(!loaded.decode(record));
}

void testRepetitionEnPassant() {
  ChessGame game;
  game.start(ChessGame::Mode::TwoPlayers, 0);
  CHECK(game.play(move("e2", "e4")));
  for (int round = 0; round < 2; ++round) {
    CHECK(game.play(move("g8", "f6")));
    CHECK(game.play(move("g1", "f3")));
    CHECK(game.play(move("f6", "g8")));
    CHECK(game.play(move("f3", "g1")));
  }
  CHECK(game.status() == ChessGame::Status::Repetition);

  Position legal = fromFen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
  Position noEp = legal;
  noEp.ep = NO_SQUARE;
  CHECK(legal.hash() != noEp.hash());
  Position pinned = fromFen("k3r3/8/8/3pP3/8/8/8/4K3 w - d6 0 1");
  noEp = pinned;
  noEp.ep = NO_SQUARE;
  CHECK(pinned.hash() == noEp.hash());

  // Old saves keep the board and mode, but restart repetition tracking.
  std::array<uint8_t, ChessGame::SAVE_BYTES> record{};
  game.encode(record);
  record[79] = 0;
  const auto checksum = [&](size_t first, size_t last) {
    uint32_t value = 2166136261u;
    for (size_t i = first; i < last; ++i) value = (value ^ record[i]) * 16777619u;
    return value;
  };
  const uint32_t sum = checksum(0, ChessGame::CHECKSUM_AT) ^ checksum(ChessGame::HISTORY_AT, record.size());
  for (size_t i = 0; i < 4; ++i) record[ChessGame::CHECKSUM_AT + i] = static_cast<uint8_t>(sum >> (i * 8));
  ChessGame loaded;
  CHECK(loaded.decode(record));
  CHECK(loaded.position().hash() == game.position().hash());
  CHECK(loaded.mode() == game.mode());
  CHECK(loaded.status() == ChessGame::Status::Playing);
}

void testUndo() {
  ChessGame game;
  game.start(ChessGame::Mode::TwoPlayers, 0);
  CHECK(!game.canUndo());
  CHECK(!game.undo());
  std::array<uint8_t, ChessGame::SAVE_BYTES> before{};
  std::array<uint8_t, ChessGame::SAVE_BYTES> after{};
  const auto roundTrip = [&](Move next) {
    game.encode(before);
    CHECK(game.play(next));
    CHECK(game.canUndo());
    CHECK(game.undo());
    game.encode(after);
    CHECK(before == after);  // board, counters, castling, last move and repetition
  };
  roundTrip(move("e2", "e4"));
  CHECK(!game.canUndo());
  CHECK(game.play(move("e2", "e4")));
  CHECK(game.play(move("d7", "d5")));
  roundTrip(move("e4", "d5"));
  CHECK(game.undo());
  CHECK(!game.canUndo());
  CHECK(game.position().board[28] == makePiece(White, Pawn));

  // One-player callers undo both plies to return to the human's turn.
  game.start(ChessGame::Mode::OnePlayer, 2);
  game.encode(before);
  CHECK(game.play(move("e2", "e4")));
  CHECK(game.play(move("e7", "e5")));
  CHECK(!game.play(move("a1", "a8")));  // rejected moves do not consume Undo
  CHECK(game.undo());
  CHECK(game.position().side == Black);
  CHECK(game.undo());
  CHECK(game.position().side == White);
  game.encode(after);
  CHECK(before == after);

  // The bounded history retains the last two plies only.
  CHECK(game.play(move("e2", "e4")));
  game.encode(before);
  CHECK(game.play(move("e7", "e5")));
  CHECK(game.play(move("g1", "f3")));
  CHECK(game.undo());
  CHECK(game.undo());
  CHECK(!game.undo());
  game.encode(after);
  CHECK(before == after);

  game.start(ChessGame::Mode::TwoPlayers, 0);
  for (Move next : {move("e2", "e4"), move("a7", "a6"), move("e4", "e5"), move("d7", "d5")}) CHECK(game.play(next));
  roundTrip(move("e5", "d6"));  // en passant restores the captured pawn

  game.start(ChessGame::Mode::TwoPlayers, 0);
  for (Move next :
       {move("e2", "e4"), move("e7", "e5"), move("g1", "f3"), move("b8", "c6"), move("f1", "c4"), move("g8", "f6")})
    CHECK(game.play(next));
  roundTrip(move("e1", "g1"));

  game.start(ChessGame::Mode::TwoPlayers, 0);
  for (Move next : {move("a2", "a4"), move("h7", "h5"), move("a4", "a5"), move("h5", "h4"), move("a5", "a6"),
                    move("h4", "h3"), move("a6", "b7"), move("h3", "g2")})
    CHECK(game.play(next));
  roundTrip(move("b7", "a8", Queen));

  game.start(ChessGame::Mode::TwoPlayers, 0);
  for (Move next : {move("f2", "f3"), move("e7", "e5"), move("g2", "g4")}) CHECK(game.play(next));
  roundTrip(move("d8", "h4"));  // Undo remains available after checkmate
  CHECK(game.status() == ChessGame::Status::Playing);

  for (int i = 0; i < 2; ++i) {
    game.start(ChessGame::Mode::TwoPlayers, 0);
    CHECK(game.play(move("e2", "e4")));
    if (i) CHECK(game.undo());
    game.encode(before);
    ChessGame loaded;
    CHECK(loaded.decode(before));
    CHECK(!loaded.canUndo());
    loaded.encode(after);
    CHECK(before == after);
  }
  CHECK(sizeof(ChessGame) < 1200);
  game.start(ChessGame::Mode::OnePlayer, 0);
  CHECK(game.play(move("e2", "e4")));
  game.encode(before);
  ChessGame resumed;
  CHECK(resumed.decode(before));
  CHECK(resumed.play(move("e7", "e5")));
  CHECK(resumed.canUndo());
  CHECK(!resumed.canUndo(2));  // no human checkpoint was loaded from disk
}

void testEngine() {
  auto engine = std::make_unique<ChessEngine>();
  // Mate in one: Qh5xf7#.
  Position position = fromFen("r1bqkbnr/pppp1ppp/2n5/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 0 1");
  for (uint8_t level = 1; level < ChessGame::LEVELS; ++level)
    CHECK(engine->bestMove(position, level, 7, realClock) == move("h5", "f7"));
  // Take the free queen.
  position = fromFen("4k3/8/8/3q4/8/8/3R4/4K3 w - - 0 1");
  CHECK(engine->bestMove(position, 2, 7, realClock) == move("d2", "d5"));
  // Every level returns a legal move from the start position.
  position.reset();
  for (uint8_t level = 0; level < ChessGame::LEVELS; ++level) {
    const auto start = realClock();
    const Move best = engine->bestMove(position, level, 11 + level, realClock);
    CHECK(position.isLegal(best));
    std::printf("level %u: %u nodes, %u ms\n", level, engine->nodes(), realClock() - start);
  }
  // A deadline stops the search and still returns a legal move.
  CHECK(position.isLegal(engine->bestMove(position, 3, 5, fakeClock)));
  Position mated = fromFen("7k/6Q1/6K1/8/8/8/8/8 b - - 0 1");
  CHECK(engine->bestMove(mated, 1, 1, realClock) == NO_MOVE);
}
}  // namespace

int main() {
  testPerft();
  testOutcomes();
  testSpecialMoves();
  testSave();
  testRepetitionEnPassant();
  testUndo();
  testEngine();
  std::printf("%s\n", failures ? "FAILED" : "PASS");
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
