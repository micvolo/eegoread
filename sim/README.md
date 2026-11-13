# Simulator (agent-only)

A tool for the agent to iterate on interface design through screenshots. It
runs the real firmware activities, fonts and layout at the panel resolution.
It is not a product and not for the user: the page shows only the screen and
the four keys (up, down, home, power). Add nothing else to it.

```sh
./eegoread sim --port 8765 &          # build + serve, no browser
curl -fsS -X POST --data 'press home' localhost:8765/input
curl -fsS -X POST --data 'tap 300 200' localhost:8765/input
curl -fsS 'localhost:8765/screen.png?settle=500' -o sim/shots/home.png
```

Read the PNG, change the code, rebuild, repeat. Input script (one per line):
`press|hold|keydown|keyup up|down|home|power`, `tap|longtap X Y [ms]`,
`swipe|drag X1 Y1 X2 Y2 [ms]`, `touchdown|touchmove|touchup X Y`, `wait MS`
(panel-native coordinates). `/state` frame counter, `/log` firmware log,
`POST /restart` restart.

Books and settings persist in the ignored `sim/sdcard` and `sim/nvs`
(`--sd DIRECTORY` for another SD). It cannot show refresh quality, ghosting,
timing, memory or power: confirm those on the device.
