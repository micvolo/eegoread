# Personal Sudoku app

This is part of the owner's private EEGO firmware, not an upstream CrossPoint
feature. Home adds Sudoku after File Transfer. No network, plugin service or
extra worker task is involved.

The header uses the same Back arrow and left-aligned title as other sections.
Tap a cell, then 1–9 to enter a value. Tap the same value again to clear it.
There is no separate Erase control. Initial clues are bold and immutable.
Notes sits at the right of the inset status row and toggles pencil mode;
its active state uses bold text and an underline. A short Power press also
toggles Notes. Up/Down select an underlined, bold digit; holding either clears
that selection. With no selected digit, a short tap writes once in the current cell. With a
selected digit, a short tap changes the selection without writing. Holding any
digit clears an existing selection, or selects it when none is active for subsequent cell taps; selected digits fill cells
without erasing a repeated value, and toggle pencil marks in Notes mode. The left side of that row shows
Expert, conflicts, completion or save errors. Touch adds no hover or flash.
Conflicts strike through the affected filled cells. Completion is checked against
the unique solution.

New asks before replacing the current puzzle, using the shared rounded popup.
All option popups mark their selected option with a leading dash instead of a
filled background. Back and the hardware Home gesture return to Home.
The New popup overlays the visible board and asks "New puzzle?" with a single Start option; Back or a tap outside cancels.
Numbers and cells can be operated by touch; holding Power still sleeps the reader. In portrait, nine generous number
buttons sit below the grid; in landscape, they form a three-by-three keypad.
Pencil marks use the same serif font as the interface, scaled down into a
centered three-by-three arrangement. The selected cell has a four-pixel border
aligned with the grid, painted after its ordinary rules.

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
the board in the same activity, using a lazily allocated shared option popup.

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
- Home with/without a recent book: five/four actions, including Sudoku and Chess, with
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
