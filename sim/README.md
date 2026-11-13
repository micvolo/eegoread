# EEGO A4 interface development

The simulator runs the real firmware activities, bundled Noto Serif UI fonts,
layout and touch routing at the device's resolution. It is not a web recreation
of the interface. No automated test suite is required.

## Run

From the repository root, after installing the dependencies listed by
`./eegoread help` and running `./eegoread build` once:

```sh
./eegoread sim
```

Open `http://localhost:8765`: the device at panel size, top-right on white.
Click to tap, drag to swipe, hold for a long press. The hairline tabs on the
edges are the keys (power on top, up/down on the side, home bar below); the
keyboard works too (←/↑, →/↓, Enter, Esc). `http://localhost:8765/debug` keeps
the rotation, zoom, PNG and log controls.

Books and settings persist in the ignored `sim/sdcard` and `sim/nvs` directories.
Add your own books to `sim/sdcard`, or select a separate SD directory with
`./eegoread sim --no-open --port 8766 --sd DIRECTORY`.
No test books, fixtures or automated test suites are bundled.

## Review a change

- Check Home with no recent book, with a book cover and with missing artwork.
- Open Library, open a book, return Home, and tap both artwork and book title.
- Check long titles/authors and rotation: menu entries must remain reachable.
- Check Settings and the control center; verify back, swipe and long press.
- Save screenshots with the PNG button, or use the local endpoints:

```sh
curl -fsS http://localhost:8766/state
curl -fsS -X POST --data 'press home' http://localhost:8766/input
curl -fsS 'http://localhost:8766/screen.png?settle=500' -o sim/home.png
```

For a checkout that reuses already downloaded PlatformIO dependencies, CMake
also accepts `-DLIBDEPS=/absolute/path/to/.pio/libdeps/eego_a4`.

Finish with `./eegoread build`. The simulator cannot measure ESP32 memory
pressure, SD throughput, physical e-ink refresh, power use or sleep/wake
reliability. Validate these on hardware before calling a performance improvement
measured.
