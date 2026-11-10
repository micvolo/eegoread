# Personal EEGO A4 firmware

This private fork targets the unlit EEGO A4. Feature lists in the upstream README describe the original firmware.

Home shows the latest available recent book's cover, title and author, plus Continue Reading, Library and File Transfer. Continue and the cover are absent when there is no available recent book. Tap the cover or Continue to resume. File Transfer opens USB Drive directly; the top-edge swipe no longer opens it. Connect the cable before entering USB Drive. Eject from the Mac to end the session and restart. USB Serial/JTAG remains the firmware recovery path.

Tap the right side of a book page to advance and the left side to go back; horizontal swipe page turns are disabled. A short Power press confirms the selected menu item. Hold Power for sleep. The reader menu retains chapters, footnotes and Home. Lists mark the current selection with a leading em dash.

Antialiasing stays enabled. Full cleanup occurs every five pages, so most page turns avoid the black cleanup flash; some ghosting between cleanups is possible. The requested horizontal margin is retained; added vertical margin is half as large, with a five-pixel minimum. Footer and battery percentage remain hidden. The sleep image stays a black tooth on white.

Bluetooth and plugins are disabled at boot and Wi-Fi starts off. Network libraries are still linked; no power or speed improvement has been measured. Settings can be edited in /.crosspoint/settings.json over USB, followed by a reboot. Firmware-enforced input, refresh, radio and menu choices override that file. Double-tap Home is ignored.

Preserve the original full-flash and SD backups outside this repository. Original firmware recovery is documented in the parent workspace's backups/RESTORE.txt.

Hardware checks: Home with/without recent books, cover/title and tap to resume, Library and leading-dash selection, short Power confirmation versus held Power sleep, page-side taps and disabled swipes, readable top/bottom margins and aligned footnotes, five-page cleanup, tooth sleep/wake, and USB entry from Home followed by transfer/eject/restart. Hardware appearance remains pending human verification.

UI revision: bundled Noto Serif replaces all built-in UI font slots (8/10/12 to 10/13/15 pt). Fixed theme geometry grows about 25%. Headers have no bottom rule. Top-edge downward gestures are disabled. Notifications wrap in a white full-width strip immediately below the header, with black text and progress. Reader typography remains separately configurable. Built-in serif subsets do not cover Hebrew or Greek. Check long labels, selection spacing, notifications/progress and all four orientations on hardware.

Build: `./.venv/bin/pio run -e eego_a4`. Install font-generation dependencies with `uv pip install --python .venv/bin/python freetype-py fonttools`, then run `python scripts/generate-personal-ui-fonts.py` from any directory. Clone this private repository with `--recurse-submodules`; its SDK fork is private too. Keep upstream remotes for reference and publish personal changes only to the private remotes.

Validation for this revision: four independent review axes completed; FreeInkUI host suite passed 321,200 checks. Main firmware formatting and diff whitespace checks passed. The SDK retains its existing local formatting to avoid unrelated churn. Physical display/USB testing is pending; check notification/progress contrast, long menu labels, leading-dash spacing, disabled top-edge swipe and each orientation.

USB detection: absence of a serial port does not imply disconnection. Check external disks and mounted volumes first. The owner permits ejecting the identified EEGO disk from macOS to leave USB Drive mode; finish file operations, eject only that disk, wait for restart, then check for USB Serial/JTAG and continue an authorized flash.

Home presentation: the current book has a centered portrait cover up to 320 pixels high, with a centered bold serif title (up to two lines) and smaller regular-weight author below. The cover shrinks to preserve room for all three menu rows in each orientation. Tap the book block or Continue Reading to resume. Missing artwork retains the existing placeholder. Verify long titles/authors and books without author metadata.

Centered Home validation: four independent review axes completed; firmware target `eego_a4` and formatting/diff checks passed. Home opts into aspect-preserving bitmap fit in the existing cover cache; other cover layouts keep their original painting. No new persistent buffer is introduced. Final appearance, taps, long metadata and all orientations still need human verification on the panel.
