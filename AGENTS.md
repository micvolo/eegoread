# eegoread

Personal EEGO A4 firmware and a host simulator of the same application.
Read [README.md](README.md), [scope](SCOPE.md) and the
[interface manual](docs/brand-manual.md) for the current product.
Only `eego_a4` is supported: ESP32-S3, 16 MB flash, 8 MB PSRAM, 768 x 552 e-ink.
No upstream merge compatibility or additional board builds are required.

## Work and verification

- Check `uname -s`, branch, remotes and status before changing files.
- Preserve existing user work. Check actual callers before removing code.
- Use installed tools and caches; `.venv/bin/pio run` builds the firmware.
- `sim/run.sh` runs real application code; its HTTP input/screenshot API is in
  [sim/README.md](sim/README.md). Prefer it for fast UI checks.
- Use `./bin/clang-format-fix -g`, relevant host tests and the final firmware build.
- Log long build output outside tracked sources. Never claim hardware checks
  from simulator results; timing, power, ghosting and ESP32 heaps are not modeled.
- Use [firmware-handoff](.agents/skills/firmware-handoff/SKILL.md) for firmware or
  build changes. Four independent read-only review axes are required. Reviewers
  inspect recorded evidence only; the main agent owns edits and verification.
- Explain concrete behavior and maintenance tradeoffs. Recognize acceptance
  already given for the same design; do not repeatedly ask for permission.
- Commit/push only when authorized. The personal destination is
  `https://github.com/micvolo/eegoread.git`, branch `main`. Never publish upstream
  or open a PR. No assistant co-author trailers.

## Code contracts

- C++20, no exceptions. Keep comments short and repository prose in plain English.
- Firmware accesses hardware/storage through `lib/hal/`. All SD handles and their
  lifetime operations use the existing storage mutex; USB Drive owns the card
  exclusively until restart.
- Preserve framebuffer ownership, input routing and activity cleanup. Account
  for internal RAM and PSRAM separately; measure performance claims on hardware.
- Keep the existing XML safety flags, dependency pins, build patches and licenses.
- Keep books, NVS settings, credentials, build caches and firmware dumps untracked.
- Detailed rules are under `.agents/rules/`; load only the relevant sections.
  Embedded dependency sources live in `freeink-sdk/`, not a separate repository.

## Device access

When serial is absent, check mounted external disks before concluding the reader
is disconnected: USB Drive mode exposes storage. The owner authorizes ejecting
only the identified EEGO volume after file operations finish, then waiting for
restart and continuing an already authorized flash. Never eject unrelated disks.
Hardware checks are the human's responsibility.
