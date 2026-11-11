# Personal Sudoku app

This is part of the owner's private EEGO firmware, not an upstream CrossPoint
feature. Home adds Sudoku after File Transfer. No network, plugin service or
extra worker task is involved.

Tap a cell, then 1–9 to enter a value. Tap the same value again or Erase to clear
it. Initial clues are bold and immutable. Notes toggles pencil mode: digits
then toggle candidates in an empty cell. Active Notes is bold/underlined and
the status reads Notes; a thin focus outline is separate from the toggle state.
Conflicts underline the affected filled cells. Completion is checked against
the unique solution.

New asks before replacing the current puzzle. Back and the hardware Home
gesture return to Home. Previous/Next, including hold repeat, move focus through
cells, digits, Notes, Erase and New; Confirm activates the focused item.
In portrait, the keypad sits below the grid; in landscape, it sits to its right.
Pencil marks use small 5x7 digit bitmaps so all nine candidates fit in a cell.

## Difficulty and randomness

The app produces random variants of two published Inkala expert grids (23 and
21 clues). Digit relabeling, band/stack and within-band/stack permutations, plus
transposition, preserve the constraints, unique solution and logical structure.
It does not generate arbitrary new clue structures or rate them on the device.
This deliberately avoids unpredictable generation delays and accidentally easy
or ambiguous random puzzles. There is no universal difficulty scale; Expert
here means variants of these fixed expert templates, not a promise that each
board is a new independent puzzle or the hardest Sudoku possible.

The independent host solver verifies unique solutions across transformed
variants. A separate naked/hidden-single solver stalls on each tested variant;
that check alone is not a universal human difficulty rating. Background on
constraint solving and hard Inkala examples: [Peter Norvig](https://www.norvig.com/sudoku.html).

## State, storage and resource ownership

`SudokuGame` owns fixed arrays for clues, solution, values and note masks. Host
size is 416 bytes. The activity owns one 260-byte save buffer and a 416-byte decode scratch game plus the existing
shared UI host; a compile-time limit keeps the complete activity below 4 KiB.
The ActivityManager creates it with checked allocation and replaces Home, so
Home's cover buffers are released. New-game confirmation temporarily retains
the Sudoku parent using the existing activity stack.

The render task only reads game state; loop-task mutations hold RenderLock.
Save snapshots are produced on the loop task, which is the sole model writer.
The save path does not acquire RenderLock because onExit already runs under it.
No full-frame copy or additional framebuffer is allocated by the app. Existing
font caches and HAL file handles retain their existing allocation/failure paths.
Runtime heap behavior and physical appearance still require device checks.

State alternates between `/.crosspoint/sudoku.bin` and `/.crosspoint/sudoku.bak`.
Each slot is 260 bytes: version 1, explicit little-endian seed, values, nine-bit
note masks, selection/mode, a wrapping revision counter and an FNV-1a checksum.
Givens and solution are reconstructed from the seed. Generation order, expert
templates and digit mapping are part of this format; change the version if
their interpretation changes. A golden seed regression test enforces that
contract. A checksum detects accidental corruption, not malicious tampering.

Writes are throttled to once per second, retried every five seconds after
failure, and attempted on exit and before sleep. Only the inactive slot is
opened/truncated; the last verified slot remains untouched. After writing,
flushing and closing, the file is read back, decoded and checked against the
expected revision/signature before switching the active slot. Repeated failed
writes therefore keep targeting the same inactive slot. No remove/rename
replacement or filesystem atomicity is assumed. At most 520 payload bytes coexist
on disk; this is not protection from failures of the SD filesystem itself.

On reopening, both slots are decoded and the newest valid revision wins, with
counter wrap handled explicitly. Invalid slots are rejected; absent/corrupt
state starts a new puzzle. While the game remains open, write failure displays
Save failed. Sudden power loss can lose the latest unsaved input. Waking normally
reaches Home; opening Sudoku restores the game.

## Validation and device checks

Run the host checks in [test/sudoku](../test/sudoku/README.md). They cover unique
solutions, both clue counts, deterministic replay, immutable clues, candidate
toggles, erasing, completed grids, corrupted/invalid saves, touch geometry and
all cell corners across eight oriented EEGO/C3 viewports.

On the EEGO, verify:

- Cold boot and restart show no CrossPoint logo/name/version splash. The first
  visible UI is Home/reader; input is drained until that first paint completes.
- Home with/without a recent book: four/three actions, including Sudoku, with
  no row clipped. Continue/title and USB Drive still open the intended activity.
- Select each corner and center cell; try a fixed clue, normal entry, all nine
  note toggles, erase, conflicts, completion, and New confirm/cancel.
- Check pencil marks and controls in all four orientations; touch targets remain
  at least 44 pixels in the tested viewports, and the grid uses one shared hit
  region to stay within the existing 24-interaction UI host capacity.
- Exit/reopen, sleep/wake/reopen and reboot/reopen: numbers and notes restore.
  Try a truncated/corrupt slot and a full/read-only SD card; failure should be
  explicit while the game is open, and retries must not overwrite the active
  verified slot.
- Repeated game/confirmation/Home transitions should release activity state.
  Inspect internal/PSRAM free space and largest blocks independently; do not
  infer lack of leaks from a combined free-memory reading.

The default sleep fallback is a plain unbranded frame. Custom sleep artwork,
including the owner's tooth image, follows its existing path. Licensing and
upstream attribution in the source repository remain intact.
