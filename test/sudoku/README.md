# Sudoku host checks

Run from the repository root:

```sh
cmake -S test/sudoku -B /tmp/eegoread-sudoku-tests -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/eegoread-sudoku-tests
ctest --test-dir /tmp/eegoread-sudoku-tests --output-on-failure
```

The engine test uses an independent MRV solver to verify unique solutions for
48 seed-transformed puzzles, checks both expert templates, and confirms that
naked/hidden singles alone do not solve them. It tests immutable givens, notes,
erasing, completion, deterministic save version 1, malformed fields and all
260 one-byte corruptions. A golden seed locks the save-generation contract. Alternating-slot tests cover failed writes/retries, older revision
rejection and revision-counter wrap.

The layout test exercises the actual drawing/hit geometry across eight oriented
EEGO/C3 viewports, checks touch sizes and panel bounds, and verifies every cell's
corners plus off-grid rejection. Physical display appearance remains a device
check, especially pencil digits, conflict underlines and selection outlines.
