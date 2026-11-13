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

Develop the interface with the real application in the host simulator:

```sh
./eegoread sim
```

The simulator shares the firmware's screens, fonts and touch routing, not a
separate UI mockup. Use a disposable SD directory with `--sd DIRECTORY` when
trying file operations. The former automated test suites have been removed.
Validate compilation with `./eegoread build`; physical display refresh, memory
limits, USB flashing and sleep/wake still need checks on the device.
