# Eegoread hardware SDK

This bundled SDK targets **EEGO Reader A4 only**. Build and flash from the
repository root with `./eegoread build` and `./eegoread flash`.

The hardware profile in `libs/hardware/BoardConfig/include/BoardConfig.h` is
shared by firmware and simulator. It preserves both A4 battery variants
(CW2015 gauge or ADC fallback), the GSLX680 touch panel, PCF8563 RTC and optional
LM3630A frontlight. An absent optional peripheral must remain absent in the UI.

Other board profiles, display backends, waveform tables, board-detection code
and device-specific tests are not bundled. Shared SDK interfaces still retain
some legacy enum names, capability guards and no-op compatibility queries;
these are not selectable hardware targets.

Focused hardware-independent checks:

```sh
sh freeink-sdk/libs/hardware/BoardConfig/test/host/run_eego.sh
sh freeink-sdk/libs/hardware/InputManager/test/host/run_eego.sh
sh freeink-sdk/libs/hardware/BatteryMonitor/test/host/run_eego.sh
python3 freeink-sdk/libs/display/FreeInkDisplay/test/host/run_uc8279c_a4.py
python3 freeink-sdk/libs/display/FreeInkDisplay/test/host/run_bus.py
python3 freeink-sdk/libs/hardware/BoardConfig/test/host/run_serial.py
sh freeink-sdk/libs/hardware/InputManager/test/host/run.sh
sh freeink-sdk/libs/ui/FreeInkUI/test/host/run.sh
```

Use `./eegoread test` for the application host suite. Host checks cannot verify
physical display refresh, USB flashing or sleep/wake behavior on the device.
