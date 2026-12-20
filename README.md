# esp32_worldclock

world clock with 1638 and more.

Dual-timezone desk clock (IST + US Eastern) on an ESP32-S3-N16R8 with a
TM1638 8-digit / 8-key / 8-LED module. The engineering plan lives in
`dual_timezone_clock_plan.md`.

## Build

- Target firmware (ESP32-S3-N16R8): `pio run`
- Host-side unit tests: `pio test -e native`
- Upload: `pio run -t upload` (device on `/dev/ttyACM0`)
- Monitor: `pio device monitor` (115200 baud)

## Status

Phase 0 scaffold: buildable project skeleton plus the timezone engine with
host-side DST tests. Hardware bring-up (TM1638) is pending per plan §9.
