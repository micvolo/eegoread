# eegoread

A personal fork of [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) (on the bundled FreeInk SDK) for the **EEGO A4** e-reader (ESP32-S3, 16 MB flash, 8 MB PSRAM, touch e-ink display, frontlight, RTC, SD card).

I made this as a side project to get backlit screens out of my evenings for better sleep, and to have a quiet, completely offline device for reading and passing time on flights. The interface is reworked around my own habits: no Wi-Fi, no Bluetooth, no settings menus, no other boards — just an EPUB reader and a few small board games.

<p align="center">
  <img src="docs/home.png" alt="Home screen" width="23%" />
  <img src="docs/reader.png" alt="EPUB reader" width="23%" />
  <img src="docs/book-info.png" alt="Book info sheet" width="23%" />
  <img src="docs/chess.png" alt="Chess" width="23%" />
</p>

## What's in it

- **EPUB reader** set in Literata everywhere, portrait or landscape, 4-gray covers and embedded images.
- **Book info sheet** fed by optional `eegoread:*` metadata in the EPUB (`scripts/curate_epub.py`).
- **Quick panel** on a side-key hold for light, warmth and rotation.
- **USB drive mode** to drop books onto the SD card over cable (`./eegoread sd`).
- **Offline games**: Chess, Italian draughts (Checkers), Othello and Sudoku.

## Install and tweak with a coding agent

This repo is set up to be driven by a coding agent (Claude Code, Codex, Cursor, Antigravity, etc.). [`AGENTS.md`](AGENTS.md) explains the codebase, the visual rules, the flash script, and a host simulator (`./eegoread sim`) that lets the agent take screenshots of UI changes before touching the device.

Clone the repo, plug the EEGO A4 into your computer over USB, open your agent in this folder, and ask it directly:

```text
Set up .venv, build the firmware, and flash my EEGO A4 on USB.
```

Once it's on the device, you can use the same loop for changes or books:

```text
Make the reading margins slightly tighter, check how it looks in the simulator, then flash it.
```

```text
Curate ~/Downloads/book.epub with verified notes in the book's language and copy it to the SD card.
```

You need Python 3 on the machine. If you want the agent to use the host simulator for UI changes, also have CMake, Ninja and a C++ compiler installed.

## Manual build and flash

```sh
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt

./eegoread build        # builds eegoread.bin (app image at 0x10000)
./eegoread flash        # rebuilds if changed, flashes only modified sectors
./eegoread flash --full # plain PlatformIO upload
```

Other helpers:

```sh
./eegoread sd           # mount the device's SD card over USB (macOS)
./eegoread sd eject     # strip macOS dotfiles, eject, reboot device
./eegoread log [SEC]    # serial log
./eegoread size [N]     # flash/RAM breakdown and delta vs last run
./eegoread sim          # host UI simulator (agent-only)
```

`eegoread.bin` is an application image at offset `0x10000`. Install it with `./eegoread flash`, not as a full-flash image at `0x0`.

## License

MIT — see [LICENSE](LICENSE). Bundled libraries, fonts and artwork retain their own licenses in [THIRD_PARTY.md](THIRD_PARTY.md).
