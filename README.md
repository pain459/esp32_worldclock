# esp32_worldclock

World-clock desk clock on an **ESP32-S3-N16R8** with a **TM1638** 8-digit /
8-key / 8-LED module. IST is fixed on the left; the right-hand digits show one
of eight major world-market clocks, selected with buttons S1–S8. The
engineering plan lives in `dual_timezone_clock_plan.md` (v2.4).

## Quick reference — buttons & LEDs

**Module 1 — world clock** (idle display: IST `HH.MM` + market `HH.MM`)

| Key | Function |
|---|---|
| S1 | Sydney |
| S2 | Tokyo |
| S3 | Hong Kong |
| S4 | Singapore |
| S5 | Dubai |
| S6 | London |
| S7 | Frankfurt |
| S8 | New York (default) |

Market selection persists across reboots.

**Module 2 — timers & date** (idle display: IST date `YYYY.MM.DD`)

| Key | Function | Details |
|---|---|---|
| S1 | Stopwatch | Starts immediately; shows `HH.MM.SS.CC` |
| S2 | Countdown | Arms the selected preset; S5 starts it |
| S3 | Pomodoro | Arms the selected preset; S5 starts it |
| S4 | Cycle preset | Countdown: 1→5→10→15→25→30→45→60 min · Pomodoro: 25/5→50/10→90/20 |
| S5 | Start / pause | Starts, pauses, resumes the running timer |
| S6 | Reset / cancel | Clears the timer and returns to the date display |
| S7 | Brightness − | Dims both modules (0–3, persisted) |
| S8 | Brightness + | Brightens both modules (0–3, persisted) |

**LEDs**

| Module | LEDs | Meaning |
|---|---|---|
| 1 | D1–D4 | Minute timer: one LED per 15 s; the leading LED blinks at ~1 Hz |
| 1 | D5–D8 | Market number in binary: D5=8, D6=4, D7=2, D8=1 |
| 2 | Stopwatch | D1–D4 minute progress (same 15 s style as module 1) |
| 2 | Countdown | D1–D8 progress bar; all blink ~5 s at completion, then back to date |
| 2 | Pomodoro | D1–D4 work progress, D5–D8 break progress |

## Display & controls

- **Left four digits:** IST (`Asia/Kolkata`), fixed reference zone.
- **Right four digits:** the selected market clock (24 h). Each group renders
  `HH.MM` — the decimal points separate hours from minutes. Each button maps
  to one market, in "follow the sun" order:

  | Button | Market | Zone |
  |---|---|---|
  | S1 | Sydney | `Australia/Sydney` |
  | S2 | Tokyo | `Asia/Tokyo` |
  | S3 | Hong Kong | `Asia/Hong_Kong` |
  | S4 | Singapore | `Asia/Singapore` |
  | S5 | Dubai | `Asia/Dubai` |
  | S6 | London | `Europe/London` |
  | S7 | Frankfurt | `Europe/Berlin` |
  | S8 | New York | `America/New_York` |

  The selection persists across reboots (NVS); default is New York. Daylight
  saving is handled automatically via POSIX TZ rules, each validated against
  its IANA zone across a full year by `test_world_markets`.

- **LEDs D1–D4 (above IST):** minute timer. One LED advances every 15 s; the
  newest (leading) LED blinks at ~1 Hz while completed LEDs stay steadily lit.
  All four lit marks a completed minute, then it resets. Aligned to the real
  clock's seconds, so it never drifts.
- **LEDs D5–D8 (above market):** selected market number in binary, weights
  D5=8, D6=4, D7=2, D8=1 (e.g. New York = 8 → only D5 lit; London = 6 → D6+D7).

## Module 2 — timers & date

A second TM1638 module (STB=15, CLK=16, DIO=17; shares module 1's CLK/DIO bus)
adds a stopwatch, countdown and Pomodoro timer, plus an idle IST date display
(`YYYY.MM.DD`, shown as dashes until the first NTP sync). Timers run in
`HH.MM.SS.CC` format where CC is centiseconds (hours clamp at 99). The timer
engines are pure, drift-free state machines (host-tested). S7/S8 adjust the
display brightness on **both** modules (persisted; the service-page slider
shares the same setting). See the quick reference above for the key mapping
and LED behavior.

## Wi-Fi & time

Credentials come from an uncommitted `.env` file in the repo root, injected at
build time by `scripts/env_flags.py` (never committed):

```
WIFI_SSID=your-ssid
WIFI_PASS=your-password
```

The device connects via DHCP (reserve a fixed IP for its MAC on the router)
and syncs time from NTP (`pool.ntp.org`), re-syncing periodically. No captive
portal, no cloud dependencies.

## Service page

A web page for servicing and administration, served on **port 8888**
(`http://<device-ip>:8888/`). The dedicated port leaves room for future
optimizations and integrating additional devices. It provides:

- **Status dashboard** (auto-refreshing): uptime, free heap, chip temperature,
  reset reason, Wi-Fi state/RSSI/IP/MAC, NTP sync state and age, IST and
  selected-market times, module-2 mode/state/phase, brightness, firmware build.
- **Live button monitors**: press S1–S8 on either module and watch the key
  indicators react (polled every 300 ms) — verifies buttons without disassembly.
- **Module 1 controls**: market selector for the right-hand digits.
- **Module 2 controls**: stopwatch / countdown / pomodoro buttons, cycle
  preset, start/pause, cancel-to-date, plus preset dropdowns (countdown
  1–60 min, pomodoro 25/5 · 50/10 · 90/20) — same operations as the physical
  keys S1–S6.
- **Per-module display self-test**: all eight digits (`8`) + all eight LEDs
  for 3 s, independently for module 1 and module 2.
- **Brightness slider**: 0–3 (the panel renders only 4 distinguishable
  levels), applied to and persisted for **both** modules
  (same NVS path and helper as the S7/S8 buttons).
- **Force NTP resync**, **reboot**, and **factory reset** (wipe settings).

JSON API: `GET /api/status`, `GET /api/keys`, `GET /api/keys2`;
`POST /api/selftest`, `POST /api/selftest2`, `POST /api/resync`,
`POST /api/reboot`, `POST /api/factory-reset`,
`POST /api/brightness?level=0-3`, `POST /api/market?index=0-7`,
`POST /api/m2?op=stopwatch|countdown|pomodoro|cycle|toggle|cancel[&preset=N]`.

## Hardware

| TM1638 pin | Module 1 (world clock) | Module 2 (timers/date) |
|---|---|---|
| STB | 4 | 15 |
| CLK | 5 | 16 (shared bus) |
| DIO | 6 | 17 (shared bus) |

Module 2 shares module 1's CLK/DIO lines; each module responds only when its
own STB is low, and the firmware serializes bus access, so there is no
contention. Powered from a dedicated regulated 5 V input. The board's
built-in LED (GPIO 48) is held off.

## Build & flash

```bash
pio run -e esp32-s3-n16r8          # build firmware
pio run -e esp32-s3-n16r8 -t upload  # flash (device on /dev/ttyACM0)
pio device monitor                 # serial console, 115200 baud
```

## Tests

Host-side unit tests run without hardware (pure `time/` and `ui/` modules):

```bash
pio test -e native
```

Eight suites / 41 cases: timezone conversion + DST, UTC clock, world-market
POSIX-vs-IANA sweep, display formatting (incl. timer/date layouts), button
debounce state machine, LED policy (minute timer blink + market binary),
timer state machines (stopwatch/countdown/pomodoro) and timer LED policies.

## Project layout

```
src/
  main.cpp            app wiring: buttons -> market -> display + LEDs
  time/               UtcClock, TimezoneService, WorldMarkets (8-zone table)
  ui/                 DisplayRenderer, ButtonController, LedPolicy
  hardware/           Tm1638Adapter (bit-bang driver: frame write, key read)
  network/            WifiManager, NtpSync
  storage/            SettingsStore (NVS: market, brightness)
  timer/              Stopwatch, Countdown, PomodoroEngine, TimerLedPolicy
  web/                ServiceServer (service web page, port 8888)
include/              BoardConfig, AppConfig, RetryPolicy
scripts/env_flags.py  .env -> .pio/env_config.h (Wi-Fi creds at build time)
test/                 host-side Unity test suites
```

## Status

Plan v2.4: world-clock mode implemented and hardware-verified — display,
button market selection with persistence, blinking minute timer, binary
market LEDs, `HH.MM` separator dots, module 2 (timers + date, brightness
keys), and the service web page (port 8888) with dashboard, per-module
button monitors, per-module self-tests, module-1 and module-2 controls.
Remaining plan items (watchdog, 72-hour soak, enclosure) are post-v1.