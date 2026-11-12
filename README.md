# eegoread

Personal firmware for the EEGO A4: reading, a local library, USB file transfer,
Sudoku and chess. One device, one firmware build, one repository.

The macOS simulator runs the same application and rendering code with simulated
hardware. It supports screenshots, touch and button input over a local HTTP API.
It does not reproduce e-ink timing, ghosting, battery use or ESP32 memory limits.

## Build and run

Use the existing `.venv/bin/pio` when available. For a fresh checkout, install
Python 3, CMake, Ninja and a C++ compiler, then:

```sh
git clone --recurse-submodules https://github.com/micvolo/eegoread.git
cd eegoread
python3 -m venv .venv
.venv/bin/pip install pioarduino==6.1.19
.venv/bin/pio run
sim/run.sh
```

The default and only PlatformIO environment is `eego_a4`. The first firmware
build downloads the pinned toolchain and libraries also used by the simulator.
The simulator opens at <http://localhost:8765> by default. Put your own books in
`sim/sdcard/BOOKS/`; this directory is never committed.

```sh
.venv/bin/pio run -t upload              # install on a connected reader
sim/run.sh --no-open --port 8766         # simulator without opening a browser
cmake -S test -B build/test
cmake --build build/test
ctest --test-dir build/test --output-on-failure
```

Tests may download GoogleTest on the first configuration. For simulator input,
screenshots and logs, see [sim/README.md](sim/README.md).

## Where things live

| Path | Purpose |
| --- | --- |
| `src/` | Application, screens and navigation |
| `lib/` | Reading engine, graphics, games and hardware wrappers |
| `freeink-sdk/libs/` | Embedded driver, UI and font dependencies |
| `sim/` | Host hardware adapters and local web controls |
| `test/` | Host regression checks |
| `scripts/` | Build patches and asset tools |
| `assets/` | Personal sleep artwork and Literata fonts with their license |

[Interface rules](docs/brand-manual.md), [personal behavior](docs/minimal-eegoread.md)
and the [hardware map](freeink-sdk/docs/eego-a4-support.md) document this device.
Some inherited source still supports other boards internally; only EEGO A4 is
built and maintained here. Existing features and storage paths are preserved.

## Repository and provenance

This repository is private for now. FreeInk sources are tracked here directly;
there is no separate SDK repository dependency. Lucide is the only Git submodule.
Build output, virtual environments, simulator books, settings and credentials
stay local. Original firmware dumps and device backups stay outside version control.
The checkout is the `eegoread/` folder itself. Obsolete snapshots and firmware
outputs have been removed. A single original-device recovery dump is kept in
ignored `.local/recovery/`; current diagnostic logs go in `.local/logs/`.
PlatformIO uses its normal incremental build directory without a duplicate
SCons artifact cache.

Derived from CrossPoint Reader and FreeInk. Preserve their copyright notices,
the root [MIT license](LICENSE), and dependency licenses including
[FreeInk's notice](freeink-sdk/NOTICE). This cleanup does not replace the existing
reading engine or claim improved device performance.
Chess artwork has its own attribution and CC BY-SA 3.0 license in
[THIRD_PARTY.md](THIRD_PARTY.md).
