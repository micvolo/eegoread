# EEGO A4 host simulator

Runs the real eegoread firmware (`src/`, `lib/`, embedded FreeInk UI and fonts) as a
macOS program. Only the hardware is simulated:

| Device part | Simulator |
| --- | --- |
| UC8279C panel 768×552 | RAM framebuffer → PNG (B/W and anti-aliasing gray planes) |
| Up / Down / Power keys, Home key, touch | Web page, keyboard, or HTTP scripts |
| SD card | `sim/sdcard/` (or `--sd DIR`) |
| NVS / Preferences | `sim/nvs/` |
| RTC | Mac clock |
| Deep sleep / restart | The program restarts itself; Power wakes it |
| Wi-Fi, file transfer, OTA, BLE, DRM books | Not available (always off or fail) |

It is host-only: nothing here is linked into firmware builds.

## Start

```sh
sim/run.sh            # builds, starts on http://localhost:8765 and opens the browser
sim/run.sh --no-open --port 8766 --sd /path/to/sd-copy
```

Needs CMake, Ninja, Xcode command line tools, and the PlatformIO libraries in
`.pio/libdeps/eego_a4` (run one `pio run -e eego_a4` first if that folder is missing).
Python 3 generates current translations as part of the simulator build, so
new firmware labels do not require a firmware rebuild before previewing them.

Put books in `sim/sdcard/BOOKS/`, fonts in `sim/sdcard/fonts/<Family>/`, and the
sleep image at `sim/sdcard/sleep.bmp`.

## Web page

- Click the screen to tap, drag to swipe, hold for a long press.
- Side buttons stay pressed while the mouse button is down.
- Keyboard: `↑`/`↓` Up/Down, `Enter` short Power, `S` held Power (sleep/wake),
  `Esc` Home tap (back), `H` Home hold (home).
- The view follows the firmware orientation (`rotation: auto`).

## Scripted control (for agents and tests)

`POST /input` takes one command per line (or `;`-separated). Commands run in order.
Coordinates are panel-native pixels (x 0–767, y 0–551).

```
up | down | power | home [ms]      short press (default 60 ms)
hold <key> <ms>                    long press
keydown <key> / keyup <key>        raw edges
tap X Y [ms] / longtap X Y [ms]
swipe X1 Y1 X2 Y2 [ms]
touchdown X Y / touchmove X Y / touchup X Y
wait <ms>
```

`?settle=MS` waits until the screen has been quiet for MS milliseconds.

```sh
curl -s -X POST 'localhost:8765/input?settle=600' --data-binary $'down\npower'
curl -s 'localhost:8765/screen.png?rot=auto' -o screen.png   # rot=0..3 to force a rotation
curl -s 'localhost:8765/state'                               # frame counter, refresh kind, rotation
curl -s 'localhost:8765/log?since=0'                         # firmware serial log
curl -s -X POST localhost:8765/restart                       # cold boot
```

## Limits

Timing, memory pressure, refresh waveforms and ghosting are not simulated.
Anything that depends on them still needs a check on the device.
