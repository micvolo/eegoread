# Personal Chess app

Part of the owner's private EEGO firmware. Home adds Chess after Sudoku.
No network, plugin service or extra worker task is involved.

Classic rules: castling, en passant, promotion with a choice of piece,
checkmate, stalemate, the fifty-move rule, threefold repetition and
insufficient material (king against king and at most one minor piece). Draws
are declared automatically.

New opens 1 player or 2 players (Back or a tap outside cancels). One player plays White against the
device and then chooses Easy, Medium, Hard or Expert:

| Level | Search | Root randomness | Time limit |
| --- | --- | --- | --- |
| Easy | 1 ply, no capture search | ±120 centipawns | 1 s |
| Medium | 2 plies + captures | ±30 centipawns | 2 s |
| Hard | 4 plies + captures | none | 4 s |
| Expert | up to 6 plies + captures | none | 8 s |

The engine is alpha-beta with quiescence, capture ordering and a material plus
piece-square evaluation. It searches a copy of the position in the loop task,
yielding every 1024 nodes, and allocates its 12 KB move stack only while
thinking. Two players sit face to face: Black's pieces are turned towards the
far side of the table.

Input: tap one of your pieces, then a marked square. Up/Down cycle through
movable pieces, or through the chosen piece's destinations; Power confirms.
Back drops the chosen piece, otherwise returns to Home.

Undo appears beside New when a move can be taken back. In two-player mode it
undoes one move; in single-player mode it takes back the device reply and the
human move, returning to the human's previous turn. It also works after a game
ends; a game-ending human move is undone alone because there was no device
reply. The last two plies are kept in RAM (under 200 bytes); reopening the app
or starting a new game clears Undo. The save-file size remains unchanged.

Idle input polling does not wait for the render lock while the e-ink panel
refreshes. Game state changes stay under that lock, and normal move saves run
after releasing it. An intermittent physical-device freeze still requires a
serial trace to confirm its cause; host checks alone cannot prove it resolved.
If a save fails, the warning remains visible and the unsaved state stays in
RAM. A new move, Undo or New retries once; leaving the app or sleeping also
retries. Idle polling never repeatedly writes to a failing card.

The game saves to `/.crosspoint/chess.bin` after every move through a
temporary file, with a checksum; an invalid save starts a new game.

Pieces: Colin M. L. Burnett's set (CC BY-SA 3.0) from Wikimedia Commons;
see [sources, license and conversion details](../THIRD_PARTY.md). The artwork is
converted with `scripts/generate-chess-pieces.py <png-dir> 56 src/activities/chess/ChessPieces.h`.

Threefold repetition counts en passant only when a legal capture exists.
Older saves preserve their board and mode; their repetition tracking restarts
once when first loaded with the corrected hashing rule.

Checks: `cmake -S test/chess -B /tmp/chess && cmake --build /tmp/chess && /tmp/chess/chess_test`
(perft on five reference positions, outcomes, special moves, save, engine).
On the device check piece legibility on hatched squares, promotion, engine
thinking time per level, face-to-face orientation and all four orientations.
