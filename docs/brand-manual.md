# EEGO interface rules

These rules are mandatory for every screen, game and popup on the device.
If a design needs an exception, change this file first; never add a local one.

## 1. Character
1. Black ink on white paper. No gray fills, no dithering, no inverted pills.
2. One serif family (the bundled UI font). Weight changes meaning; size changes
   hierarchy.
3. Every mark has one meaning. Never reuse a mark for something else.
4. Fewer elements win. Remove before adding.

## 2. The two selection marks
Only these two marks show selection. Their geometry lives in
`freeink-sdk/libs/ui/FreeInkUI/include/components/text-selection.h`.

| Meaning | Mark | Geometry |
| --- | --- | --- |
| Focus: what Confirm will activate | em dash before the label | 16 × 2 px, 8 px before the text, centered on the text band |
| Active choice: the current option | bold label + underline | 2 px, text width, top 3 px above text bottom, last line when wrapped |

1. Draw them only with `drawEmDash`, `drawEmDashBefore` and `drawTextUnderline`.
   Never copy coordinates into an activity.
2. Focus and active choice are independent. A focused active item shows both.
3. Plain rows (books, chapters, menu entries) show focus only. Opening a row
   never makes it an active choice.
4. No triangles, bitmaps, boxes, gray bars or tap flashes as selection.
5. Underline means "active choice" only. Errors use a strike-through, links
   and headings use no underline.
6. Grid games are the one place without text: the focused cell gets a 4 px
   frame aligned with the grid lines.

## 2b. Choices and toggles
| Control | Look | Confirm does |
| --- | --- | --- |
| Action row (open, delete, a menu entry) | plain label | runs the action |
| Value row (font size, orientation) | label left, current value as plain text right | opens a picker popup |
| On/off row | label left, `On` / `Off` as plain text right | flips the value in place |
| Picker option | current value bold and underlined | sets the value and closes |
| Inline choice (tabs, Sudoku digits, Notes) | active one bold and underlined | sets it |

1. No switches, check boxes, radio circles or filled pills. On/off rows use
   `BaseTheme::setCheckboxRow`, which writes the `On`/`Off` value.
2. A picker opened with the current value marks it with
   `OptionPopup::markCurrentChoice()`. Confirmations never mark an option:
   they only show focus.
3. Bold is reserved for the active choice, screen titles and given values
   (Sudoku givens). Do not bold labels for emphasis; Home rows, the book
   title included, share one weight.

## 2a. Board games
1. Board squares follow printed diagrams: light squares are paper, dark
   squares use 1 px diagonal hatching every 4 px. This is the only pattern
   allowed on the device and it never marks state.
2. Pieces are black line art with a white silhouette, so they stay readable
   on hatched squares.
3. Chosen piece and button focus: the 4 px cell frame.
4. Possible destinations: a solid dot with a white halo, centered on empty
   squares, in the top-right corner on captures.
5. Game state (turn, check, result, last move) is text in the status row,
   never a board mark.
6. Boards take the full width of the safe area and start at the top of the
   content area, so Sudoku and Chess boards share size and position. Text
   below keeps the usual side margin; Sudoku digit keys sit under their
   columns.
7. A book's own group (Home current book, book information facts) is
   separated from the rest by a section gap; authors use the small label
   font under the title.

## 3. Lists
1. Use `UiListActivity` / `UiTabListActivity` and the shared `fui::list`.
2. Rows keep the reserved leading gutter so the dash never moves the text.
3. Information that cannot be activated is never focusable: set
   `enabled = false` and keep button navigation off those rows.
4. Separate groups with whitespace (`ListItem::gapBefore`, theme
   `sectionGap`), not rules or headings, unless a heading adds information.
5. Long labels wrap; titles and authors on Home may use an ellipsis.
6. Wrapped labels are balanced (even lines, no lone last word) and hang from
   their first line: the focus dash and the row icon align with line one.

## 4. Buttons and input (all screens)
| Input | Short | Hold |
| --- | --- | --- |
| Screen key (below the panel) | Back | Home |
| Power | Confirm | Sleep |
| Up / Down | Previous / next (focus or page) | Page or game-specific clear |

Up is always previous and Down always next, in every orientation. Buttons
never follow screen rotation.

1. Back always leaves the current level; it never confirms or deletes.
2. A long press must consume its release; one gesture, one action.
3. Short and long presses always have different results.
4. Games may map Power to their single primary toggle (Sudoku: Notes). This
   is the only allowed exception and must be documented in the game's doc.
5. Touch: tap = Confirm on that item. No hover states.

## 5. Layout
1. Shared header: Back arrow, left title, 80 px band, no bottom rule. A tap
   on the title goes back like the arrow (up to half the header width, so
   right-side actions stay free).
2. Derive geometry from the oriented safe area. Check portrait, inverted and
   both landscapes.
3. Use theme spacing tokens (`spaceMd`, `sectionGap`, `listSidePadding`).
   No magic numbers in activities.
4. Preserve touch areas when changing decoration.

## 6. Popups
1. Shared `OptionPopup`: rounded frame, one option per row, stacked like a
   list. Never two columns or side-by-side buttons.
2. Title, subject line, message and options share one left edge, after the
   reserved dash gutter. Nothing in the popup is centered.
3. Options use the em dash for focus and bold + underline for the active
   choice (§2b), never a fill.
4. Back or a tap outside closes without acting. Popups have no Cancel row;
   a confirmation lists only its action ("Delete", "Start").
5. The screen underneath stays visible (no dimming).
6. Status messages use the bottom black strip with white text, centered
   on the ink (cap height to baseline) with equal space above and below.
7. Slider dialogs keep their `-` `+` `Confirm` row: a stepper is not a choice
   list.

## 7. Code
1. Visual primitives belong to the SDK (`text-selection.h`, list, tab bar,
   option dialog). Theme policy belongs to `UIThemeTokens`.
2. No extra framebuffers, per-screen tasks or render-time allocations.
3. Comments are short and say why.

## 8. Before shipping
1. Check long labels, missing metadata, empty lists, focus versus active
   state, popups, press/hold/release and all four orientations.
2. Run the FreeInkUI host suite, the Sudoku and Chess tests, formatting and the
   `eego_a4` build.
3. A build does not prove appearance; verify on the panel.
