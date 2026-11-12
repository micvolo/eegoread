# Personal EEGO A4 firmware

This private fork targets the unlit EEGO A4. The root README describes this personal project.

Home shows the latest available recent book's cover, title and author, plus the book title, Library, File Transfer, Sudoku and Chess in compact menu rows. The title row includes a very small author subtitle. The book row and cover are absent when no recent book is available. Tap the cover or title row to resume; an empty title falls back to Continue Reading. File Transfer opens USB Drive directly; the top-edge swipe no longer opens it. Connect the cable before entering USB Drive. Eject from the Mac to end the session and restart. USB Serial/JTAG remains the firmware recovery path.

Tap the outer right quarter of a book page to advance and the outer left quarter to go back; the middle half never turns pages; a center tap opens book information and chapters. Horizontal swipes also turn pages. A short Power press confirms the selected menu item. Hold Power for sleep. Book information shows the title, available author, chapter pages, estimated whole-book page total and current percentage, in one scrollable list together with the chapters. Lists mark the current selection with a leading em dash.

Antialiasing stays enabled. Full cleanup occurs every fifteen pages, so most page turns avoid the black cleanup flash; some ghosting between cleanups is possible. The reading side margin is three pixels; added vertical margin is half as large, with a five-pixel minimum. Footer and battery percentage remain hidden. The sleep image stays a black tooth on white.

Bluetooth and plugins are disabled at boot and Wi-Fi starts off. Network libraries are still linked; no power or speed improvement has been measured. Settings can be edited in /.crosspoint/settings.json over USB, followed by a reboot. Firmware-enforced input, refresh, radio and menu choices override that file. Double-tap Home is ignored.

The checkout is the eegoread workspace root. Personal art and fonts live in assets/. A single original-device full-flash dump and recovery instructions remain locally in ignored .local/recovery/. Old workspace snapshots and firmware output copies have been removed. Never upload the private dump.

Hardware checks: Home with/without recent books, cover/title and tap to resume, Library and leading-dash selection, short Power confirmation versus held Power sleep, page-side taps and horizontal swipes, readable top/bottom margins and aligned footnotes, fifteen-page cleanup, tooth sleep/wake, and USB entry from Home followed by transfer/eject/restart. Hardware appearance remains pending human verification.

UI revision: bundled Noto Serif replaces all built-in UI font slots (8/10/12 to 10/13/15 pt). Fixed theme geometry grows about 25%. Headers have no bottom rule. Top-edge downward gestures are disabled. Notifications wrap in a black full-width strip touching the bottom screen edge, with small centered white text and white progress. Reader typography remains separately configurable. Built-in serif subsets do not cover Hebrew or Greek. Check long labels, selection spacing, notifications/progress and all four orientations on hardware.

Build: `./.venv/bin/pio run -e eego_a4`. Install font-generation dependencies with `uv pip install --python .venv/bin/python freetype-py fonttools`, then run `python scripts/generate-personal-ui-fonts.py` from any directory. Clone this repository with `--recurse-submodules` for Lucide icons. SDK sources are ordinary tracked files; there is no separate SDK repository. Publish personal changes only to micvolo/eegoread.

Validation for this revision: four independent review axes completed; FreeInkUI host suite passed 321,200 checks. Main firmware formatting and diff whitespace checks passed. The SDK retains its existing local formatting to avoid unrelated churn. Physical display/USB testing is pending; check notification/progress contrast, long menu labels, leading-dash spacing, disabled top-edge swipe and each orientation.

USB detection: absence of a serial port does not imply disconnection. Check external disks and mounted volumes first. The owner permits ejecting the identified EEGO disk from macOS to leave USB Drive mode; finish file operations, eject only that disk, wait for restart, then check for USB Serial/JTAG and continue an authorized flash.

Home presentation: a centered portrait cover up to 480 pixels high sits above five compact left-aligned menu rows. The first slot is the bold book title with a very small regular author underneath; long title/author text uses an ellipsis. The cover shrinks to preserve all menu slots in each orientation. Missing artwork retains the placeholder. Verify long metadata, missing titles/authors and touch/button activation.

Home validation: four independent review axes completed; firmware target `eego_a4` and formatting/diff checks passed. Home opts into aspect-preserving bitmap fit in the existing cover cache; other cover layouts keep their original painting. No new persistent buffer is introduced. Final appearance, taps, long metadata and all orientations still need human verification on the panel.

Library filters have no background or underline; the active label is bold, others regular. Hold Previous/Next while filters have focus to move left/right; Confirm steps forward. Back from the book list restores filter focus. USB Drive exits with Back/Power while waiting for a host; once mounted, eject on the computer or disconnect the cable and wait for the suspend timeout. No forced software disconnect is added.

Refresh experiment: cleanup is now every 15 pages instead of 5. This removes some periodic cleanup pauses; normal page-refresh duration and panel waveforms are unchanged. More ghosting is possible. Check at least 15 turns, contrast, quarter-zone taps in all orientations, and Home/Library interactions on the device.

Latest simplification: all Home labels align left, the cover is larger and centered above the labels. Library header Search and Sync/Rebuild icons are hidden; their existing non-header entry points remain. Book page totals extrapolate current chapter page density using its byte-weighted share of the book; they are estimates, can vary between chapters/font sizes, and show unavailable when no valid chapter density exists. No whole-book pagination is run when opening the menu. Verify title wrapping, unknown totals, chapter selection, hardware Home navigation, and portrait/landscape menu visibility.

From the book information menu, the hardware Home gesture returns directly to the homepage; Back closes the menu and resumes reading. Fitted Home artwork is centered within its centered slot.

Book information keeps the original title/back-arrow header; only the summary data and action list are simplified. EPUB pages refer to this device layout, not printed pages. The app paginates chapters on demand; a whole-book total extrapolated from current chapter density is approximate and may change between chapters, fonts, margins or orientations. An exact total would require paginating the entire book for the current layout. Check the bottom notification strip and white progress on loading/image conversion, centered artwork, left-aligned menu labels and book-menu Back/Home on hardware.

The notification background reaches the physical bottom edge; text and progress remain above the oriented bezel inset so they stay visible on the EEGO panel.

Book information separates current chapter page/total, estimated whole-book total, and percentage on three lines. Chapter totals can still be provisional while background chapter pagination is building. Percentage uses completed chapters weighted by EPUB content-byte size plus the fractional position in the current chapter; it does not divide the current page by the estimated whole-book total. It is an approximation, not word-count-based progress. Word counts or reading-time estimates would be more comparable across books than screen pages or EPUB file sizes; this revision adds no word-count scanner.

Home spacing refinement: rows have no inter-row gap or extra vertical padding, preserve minimum touch heights, and grow when the title/author block needs more room. The leading em dash centers vertically on the title band, so an author subtitle no longer pulls it downward. Verify the selected book with and without author metadata.

Compact Home/readability revision: Home rows have zero gap and zero extra content padding, while preserving minimum touch heights. The author row grows only to fit its two text lines; the other rows need not share that height. Menu starts closer to the cover, keeping the existing artwork budget. Reader size is fixed at 16 pt at boot, overriding the saved size, so the existing layout/font cache handling repaginates as needed. Center taps open book information; page link taps and page long-press selection remain disabled. Only outer-quarter taps turn pages. Short Power/Confirm still opens the book menu; Home/Back hardware behavior remains. Verify center taps open information and holds do nothing, both edge zones work, font/reflow/progress are sensible, and all five Home actions remain visible and usable in every orientation.

Reading typography: after loading settings, the personal firmware uses justified paragraphs, line height 120% of point size, half-line extra space between paragraphs, and no first-line indentation. Reader size is 16 pt; font family, antialiasing, word spacing and tracking retain their existing choices; side margins are three pixels. These layout settings use the existing render specification and cache keys; pagination updates for the new layout. Font size and line spacing affect words per screen and page totals; the byte-weighted progress method is unchanged. Inspect long paragraphs, headings, italics, chapter transitions, no clipped descenders, and sensible position after repagination in portrait and both landscape directions.

Sudoku and Chess are available from Home; see [Sudoku](sudoku.md) and [Chess](chess.md) for rules, input, save behavior and checks. Cold boot goes straight to Home/reader without a logo/version splash, and the default sleep fallback is unbranded. The custom tooth sleep image is retained.

Clockwise reading trial: the reader uses panel-native landscape (`LANDSCAPE_CCW` in the device-orientation enum), which rotates the text 90 degrees clockwise relative to Portrait. The renderer maps this landscape frame to physical `(x,y)`; its former portrait frame mapped to `(y,H-1-x)`. Touch positions pass through `tapToLogical` before quarter-width page-turn classification, so the outer 25% left/right strips follow the rotated text; the middle half does not turn pages, and a center tap opens book information. Reader exit restores Portrait for Home and Sudoku. Font remains 16 pt, justified, with 120% line height. Existing viewport-based cache validation repaginates for the wider/shorter frame. On the device check clockwise direction, left/right taps at the new text edges, center-tap information, Power menu access, sensible progress after reflow, and return to portrait Home.

### Book information and spacing

- A center tap opens book information and the chapter list on the same screen.
- Title, author, progress, chapter pages and estimated total pages use existing EPUB data; missing optional data is omitted.
- Information rows are not focusable; Up/Down and Confirm act on chapters only. Whitespace separates them from the first chapter.
- Back returns to the same reading position; selecting a chapter jumps to it.
- On every screen a short tap on the screen key is Back and holding it goes Home. A short Power press is Confirm (Sudoku: Notes).
- Battery indicators are hidden in headers and reading status bars. Headers use a shorter 80 px band with no top padding.
- Reading side margins are 3 px; font 16, justified text, 120% line spacing and clockwise orientation stay unchanged.
- Refresh/cache experiments are suspended and excluded from this build.
