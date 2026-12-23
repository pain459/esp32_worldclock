# World Clock — Engineering Implementation Plan

**Version:** 2.4.1  
**Status:** Core implemented and hardware-verified (world clock, LEDs, buttons, Wi-Fi/NTP); service web page added in v2.1. Stability: heap-exhaustion reset from the 72-hour soak fixed in v2.4.1. Remaining: watchdog, enclosure (post-v1); 72-hour soak re-run pending.  
**Hardware:** ESP32-S3-N16R8 + TM1638 eight-digit, eight-key, eight-LED board  
**Display:** IST (`Asia/Kolkata`) fixed on the left + one selected world-market clock on the right (default New York `America/New_York`), switched by S1–S8  
**Power:** Dedicated regulated 5 V input  
**RTC:** Not included in v1  

### Changelog
- **v2.4.1 (2026-12-23):** Fixed the **heap-exhaustion reset** found in the 72-hour soak (device rebooted every ~21 min, wiping the RAM-only stopwatch). Root cause: `TimezoneService::toZone` re-applied the zone's `TZ` via `setenv`/`putenv` on **every render**; this toolchain links **picolibc**, whose `putenv` calls `setenv`, which allocates and leaks the overwritten env entry (~15 B/call). With two zones interleaved at 5 Hz this drained ~210 B/s until `ESP_ERR_NO_MEM` → `abort()`. Fix: fixed-offset zones (no DST rule) now convert **arithmetically** via `gmtime_r(epoch + offset)` — no env, no allocation, thread-safe; DST zones keep the libc TZ mechanism but `setenv` fires **only when the active zone changes** (mutex-guarded `getenv` check; `tzset` does not allocate). Measured **0 B/s** post-fix (was 210–227 B/s). Also added a **heap guard** (deliberate `ESP.restart()` below `app::HEAP_GUARD_BYTES` = 48 KB instead of an assert-panic) and permanent `heap=` telemetry in the serial status line.
- **v2.4 (2026-12-20):** Service page gained **module 2 controls** mirroring
  physical keys S1–S6 (stopwatch, countdown/pomodoro arming with preset
  dropdowns, cycle preset, start/pause, cancel-to-date via `POST /api/m2`),
  a **separate module-2 self-test** (`/api/selftest2`, own 3 s window), a
  second live button monitor (`/api/keys2`), and module-2 mode/state/phase in
  `GET /api/status`. Module-2 key handling was refactored into shared
  operations (`m2Stopwatch`/`m2CountdownArm`/`m2PomodoroArm`/`m2CyclePreset`/
  `m2Toggle`/`m2Cancel`) so keys and web use one code path. Brightness range
  narrowed to **0–3**: this panel renders only 4 distinguishable levels (UI
  slider, API validation, S7/S8 keys, NVS default and load-time clamp all
  updated via `app::MAX_BRIGHTNESS`).
- **v2.3 (2026-12-20):** Added **module 2** (§12): a second TM1638 on the shared CLK/DIO bus with its own STB (GPIO 15/16/17). Idle display is the IST date (`YYYY.MM.DD`); S1–S8 drive a stopwatch and countdown timer (`HH.MM.SS.CC`, centiseconds), a Pomodoro engine with presets (25/5, 50/10, 90/20), and brightness −/+ affecting both modules. New pure state machines (`Stopwatch`, `Countdown`, `PomodoroEngine`, `TimerLedPolicy`) are host-tested; `DisplayRenderer` gained `renderTimer`/`renderDate`. All hardware-verified.
- **v2.2 (2026-12-20):** Decimal points now serve as the hours/minutes separator: each four-digit group renders `HH.MM` (the dot is bit7 of the second digit's segment byte on each side). The display self-test lights all segments including the dots. `test_display_format` updated accordingly.
- **v2.1 (2026-12-20):** Added a **service/admin web page** (§11, `src/web/ServiceServer`) on **port 8888** — the dedicated port leaves room for future optimizations and integrating additional devices: status dashboard (uptime, heap, chip temp, reset reason, Wi-Fi, NTP age, zone times), live button monitor, display self-test (all digits + LEDs), market/brightness controls, force NTP resync, reboot and factory reset. Brightness, previously deferred (§10), is now available via the page. Also fixed a latent NVS bug found during testing: settings were written with `putUInt` but read with `getUChar`, so market/brightness never survived a reboot (type mismatch returned defaults).
- **v2.0 (2026-12-20):** World-clock pivot per user direction ("a world clock, not a menu abyss"). The right-hand zone is no longer fixed ET: **S1–S8 each select one of eight major world-market clocks** (Sydney, Tokyo, Hong Kong, Singapore, Dubai, London, Frankfurt, New York) shown on the right while **IST stays fixed on the left**; the selection persists to NVS (default New York). LEDs repurposed into two groups: **D1–D4 = minute timer** (one LED fills every 15 s, all four lit = completed minute, then resets; derived from the real clock so it never drifts) and **D5–D8 = selected market number in binary** (weights D5=8, D6=4, D7=2, D8=1, MSB→LSB). Brightness buttons, the SETTINGS workflow (§4.5), temporary views (date/seconds/diagnostics/status) and the display-order swap are deferred (§10). The time engine (`TimezoneService`/NTP/Wi-Fi), TM1638 driver and host tests carry over unchanged; the eight market POSIX TZ strings are validated against their IANA zones across a full year.
- **v1.2 (2026-12-20):** Wi-Fi provisioning changed for the actual network setup: credentials via uncommitted `.env` injected at build time (`scripts/env_flags.py`), DHCP addressing (router reserves a fixed IP for the device MAC); captive portal removed (deferred, §10). Board built-in RGB LED held off at boot (§3.3). Settings no longer store Wi-Fi credentials (§5.3).
- **v1.1 (2026-12-20):** Resolved open design items — timezone mechanism fixed (POSIX TZ behind `TimezoneService`), 12/24-hour deferred out of v1 (S3 short-press repurposed to display-order swap), settings workflow and factory reset defined (§4.5), no-time/provisioning display states defined (§4.6), SECONDS digit layout fixed, NTP servers/backoff specified, level-shifting candidates named, TM1638 single-burst update rule added, latency acceptance criteria added, test matrix and risk table extended, deferred features collected in §10.
- **v1.0:** Initial design baseline.

## 1. Objective and scope

Build a self-contained world-clock desk clock displaying IST (fixed reference) and a selected world-market time simultaneously as `HHMM HHMM` on the eight-digit TM1638 module. Eight buttons select among eight major market clocks, eight LEDs act as a minute timer and market selector, daylight-saving changes are handled automatically, and network failures are recoverable. Run all logic on the ESP32-S3 without cloud or server dependencies.

### In scope
- Wi-Fi provisioning, SNTP time acquisition, UTC-based timekeeping, IANA-style timezone conversion including EST/EDT.
- Stable dual-zone display, button debouncing and long-press actions, LED state management, NVS configuration, diagnostics, watchdog and automated tests.
- Dedicated 5 V power distribution, logic-voltage compatibility validation, and eventual enclosure.

### Out of scope for v1
- Battery backup, DS3231 RTC, mobile application, remote backend, cloud services, alarms, audio, additional displays.

## 2. Acceptance criteria for the finished product

1. Both zones appear simultaneously in normal (world-clock) mode: left four digits IST (fixed), right four digits the selected world market, 24-hour time; the selected market is persisted (default New York).
2. Correct conversion across daylight-saving transitions in every DST-observing market (including dates around the transition); never use a fixed IST–market offset.
3. Time derives from a single UTC source; no independent per-zone counters.
4. All eight buttons and eight LEDs pass individual hardware and application tests.
5. Normal display returns automatically after temporary views and is never blocked by Wi-Fi operations.
6. Once time is synchronized, network outages do not freeze the clock; degraded status is visible.
7. On cold boot without valid time, the device does not display fabricated clock values.
8. Configuration persists across reboots; no repeated flash writes on each UI refresh.
9. The hardware has no 5 V signals directly driven into ESP32-S3 GPIOs.
10. Continuous 72-hour soak test passes with no crashes, stuck buttons or persistent display corruption.
11. A button press produces a visible response in under 100 ms; a time tick updates the display in under 250 ms.
12. The no-time state displays `--------` (all dashes) per §4.6; no plausible clock values are ever shown before the first valid UTC sync.

## 3. Hardware and electrical design

### 3.1 Bill of materials

| Item | Quantity | Status | Notes |
|---|---:|---|---|
| ESP32-S3-N16R8 development board | 1 | Selected | Verify actual board pinout and 5 V input marking |
| TM1638 eight-digit / eight-button / eight-LED module | 1 | Selected | Verify IC, header order and power requirements |
| Regulated 5 V supply | 1 | Required | Prefer reputable USB 5 V / 2 A or equivalent with suitable cable/connector |
| Logic-level interface | As needed | Conditional | Must safely translate TM1638 5 V DIO toward 3.3 V ESP32; STB/CLK also validated |
| Hook-up wires and connectors | Set | Required | Short leads, secure common ground |
| Enclosure, spacers, mounting hardware | Set | Phase 6 | Insulated mechanical support |
| DS3231 RTC | 0 | Deferred | Future enhancement |

### 3.2 Preliminary pin assignment

| Signal | ESP32-S3 GPIO | TM1638 header | Notes |
|---|---|---|---|
| STB | GPIO4 | STB | Confirm not reserved on actual board |
| CLK | GPIO5 | CLK | Confirm not reserved on actual board |
| DIO | GPIO6 | DIO | Bidirectional; verify safe voltage translation |
| Power | Board documented 5 V input | VCC | Both supplied from regulated 5 V rail, if module rated 5 V |
| Ground | GND | GND | Shared ground |

**Pin rationale:** GPIO 4/5/6 are not strapping pins on the ESP32-S3 (strapping: GPIO 0, 3, 45, 46), not USB (GPIO 19/20), and not flash (GPIO 26–32). On N16R8 (octal-PSRAM) modules GPIO 33–37 are consumed by PSRAM and must be avoided. Confirm against the actual board silkscreen during CLK-101.

**Hold point:** Do not wire or power the TM1638 until header pin order, supply voltage, module IC and bidirectional DIO logic levels are verified. ESP32-S3 pins are not 5 V tolerant. Two concrete candidate interfaces, in test order:
1. **Module VCC = 3.3 V, direct wiring.** All three signal lines are inherently level-compatible; brightness is reduced — verify readability (CLK-102/106). Test this first.
2. **Module VCC = 5 V with level shifting.** BSS138 bidirectional shifter on DIO (suitable at TM1638 speeds; a generic one-way shifter is not suitable for bidirectional DIO). CLK/STB are one-way ESP32→module: direct connection only if the module's VIH is confirmed ≤ 3.3 V, otherwise shift them too.

### 3.3 Power design

- Dedicated regulated 5 V supply feeds a small distribution point, then the ESP32 board's supported 5 V input and the TM1638 VCC.
- Do not inject 5 V into the ESP32 3V3 pin.
- Verify current draw with all eight LEDs and all digits lit at maximum brightness, including Wi-Fi peaks.
- Check voltage at both boards under load, ground integrity, connector polarity and temperature.
- Provide strain relief and insulating standoffs in the enclosure.
- The board's built-in RGB LED (variant `RGB_BUILTIN`, GPIO 48) is explicitly held off at boot; its intended use is deferred to a future plan.

## 4. User-interface specification

### 4.1 Normal display

- Digits 1–4: IST `HHMM` (fixed reference zone).
- Digits 5–8: selected world-market `HHMM` (S1–S8, §4.3; default New York).
- Default 24-hour format with leading zeros.
- Decimal points serve as the hours/minutes separator: each group renders `HH.MM` (the dot is bit7 of the second digit's segment byte on each side).
- Physical zone labels should be printed/engraved near the digit groups; the 7-segment hardware cannot reliably spell full zone names. The right-hand label changes with the selected market (shown on the service page and via the D5–D8 binary indicator).
- Each market's zone follows its own DST rules (e.g. New York EST↔EDT, London GMT↔BST, Sydney AEST↔AEDT); the underlying UTC time remains continuous.

### 4.2 Modes

| Mode | Entry | Contents | Exit |
|---|---|---|---|
| DUAL (world clock) | Default | IST HHMM (left, fixed reference) + selected market HHMM (right) | Persistent |

The right-hand zone is the world market selected by S1–S8 (§4.3) and persisted across reboots (default New York). In v2.0 market selection is the only user interaction; the temporary views (date, SECONDS, diagnostics, Wi-Fi status) and the SETTINGS workflow are deferred (§10). The board renders digits and `-` only; never imply it can show letters it cannot render.

### 4.3 Button mapping (world-market selector)

Each button carries one major world-market clock; a short press selects it for the right-hand digits. IST stays fixed on the left as the reference. There are no long-press actions in v2.0. Markets are ordered "follow the sun" (earliest open → latest close).

| Button | Market | IANA zone | POSIX TZ |
|---|---|---|---|
| S1 | Sydney | `Australia/Sydney` | `AEST-10AEDT,M10.1.0,M4.1.0/3` |
| S2 | Tokyo | `Asia/Tokyo` | `JST-9` |
| S3 | Hong Kong | `Asia/Hong_Kong` | `HKT-8` |
| S4 | Singapore | `Asia/Singapore` | `SGT-8` |
| S5 | Dubai | `Asia/Dubai` | `GST-4` |
| S6 | London | `Europe/London` | `GMT0BST,M3.5.0/1,M10.5.0/2` |
| S7 | Frankfurt | `Europe/Berlin` | `CET-1CEST,M3.5.0,M10.5.0/3` |
| S8 | New York | `America/New_York` | `EST5EDT,M3.2.0,M11.1.0` |

**Behavior:** debounce 30–50 ms, one short press per physical press (no auto-repeat while held), button events queued independently of display refresh, press → visible response < 100 ms. The selected market persists to NVS and is restored at boot (default New York). Each market's POSIX TZ string is validated against its IANA zone across a full year (DST included) by `test_world_markets`.

### 4.4 LED mapping (minute timer + market selector)

The eight LEDs split into two independent, non-overlapping groups:

| LEDs | Function | Behavior |
|---|---|---|
| D1–D4 | Minute timer | One LED "fills" every 15 s: D1 at 0–14 s, +D2 at 15–29 s, +D3 at 30–44 s, +D4 at 45–59 s. The **most recent (leading) LED blinks at ~1 Hz** to mark the passing seconds while earlier LEDs stay steadily lit; all four lit marks a completed minute, then it resets to D1. Derived from the real clock's seconds (`sec % 60`), so it stays aligned to `:00` and never drifts. |
| D5–D8 | Market selector | Selected market number (1–8) in binary, weights **D5=8, D6=4, D7=2, D8=1** (MSB→LSB, "computer-science order"). Persistent — reflects the current selection at all times, including at boot. |

Because the groups do not overlap, the minute timer and the market selector coexist without conflict. Before the first valid UTC sync the minute timer is meaningless, so only the market selector (D5–D8) is shown. Example: New York = 8 = `1000` → only D5 lit; Sydney = 1 = `0001` → only D8 lit; London = 6 = `0110` → D6+D7 lit.

### 4.5 Settings workflow (SETTINGS mode)

> **Deferred in v2.0.** The SETTINGS workflow is not exposed through the buttons in the world-clock UI (see §10); the only persisted user selection is the market (§4.3). The workflow below is retained for a future revision.

- Entry: long-press S7. Fields cycle with S7 in fixed order: brightness (1–8) → display order (IST–market / market–IST) → work-hours start (0–23) → work-hours end (0–23) → factory reset.
- Adjust: S5/S6 decrease/increase (or toggle). Factory reset: S6 selects `RESET?`, S8 confirms, S4 cancels.
- Exit: S8 saves and exits; 30 s inactivity timeout exits without saving uncommitted changes.
- Writes: changes are staged in RAM; a single NVS write occurs on save/timeout (satisfies AC 8 — no flash writes on UI refresh). Wi-Fi re-provision writes credentials immediately via the WiFi stack.
- Settings carry a schema version; on mismatch or corruption, safe defaults are used (CLK-501).

### 4.6 No-time and network-credential states

- No valid UTC time: all eight digits show `-` (`--------`); minute timer (D1–D4) off; market selector (D5–D8) still shows the selected market.
- Wi-Fi credentials come from an uncommitted `.env` file at the repo root, injected at build time (`scripts/env_flags.py` generates `.pio/env_config.h`); the device uses DHCP (the router reserves a fixed IP for the device MAC). No SoftAP/captive portal in v1.
- With empty credentials the firmware runs with Wi-Fi disabled and logs this; the display still shows the no-time state.
- After connecting, the display stays `--------` until the first successful SNTP sync; connection alone does not imply valid time.

## 5. Firmware architecture

```text
src/
  main.cpp
  app/AppController.{h,cpp}
  time/UtcClock.{h,cpp}
  time/TimezoneService.{h,cpp}
  network/WifiManager.{h,cpp}
  network/NtpSync.{h,cpp}
  hardware/Tm1638Adapter.{h,cpp}
  ui/DisplayRenderer.{h,cpp}
  ui/ButtonController.{h,cpp}
  ui/LedPolicy.{h,cpp}
  ui/ViewStateMachine.{h,cpp}
  storage/SettingsStore.{h,cpp}
  diagnostics/HealthState.{h,cpp}
include/
  BoardConfig.h
  AppConfig.h
test/
  test_timezone/
  test_display_format/
  test_led_policy/
  test_button_state/
  test_settings/
docs/
  wiring.md
  hardware_validation.md
  acceptance_tests.md
platformio.ini
README.md
```

### 5.1 Time source

- Maintain UTC epoch in ESP32 system time after successful SNTP sync.
- Convert UTC to local zones via POSIX TZ strings behind the `TimezoneService` interface: `TZ=IST-5:30` for Asia/Kolkata and `TZ=EST5EDT,M3.2.0,M11.1.0` for America/New_York (US DST rules since 2007), applied per zone with `setenv("TZ", …)` + `tzset()` + `localtime_r()` on the shared UTC epoch. This is lightweight and host-testable; no tz database ships in v1.
- If configurable zone selection ships (future, §10), swap the `TimezoneService` implementation to a tz database without changing the interface.
- Display conversion is UTC→local only, so it is never ambiguous; during fall-back the repeated 01:xx hour renders identically for both passes and D6 reports the active DST state.
- NTP: query `pool.ntp.org`, `time.cloudflare.com`, `time.google.com` round-robin; on failure or implausible answer, retry with backoff 1 min → 5 min → 15 min → hourly. After first sync, resync every 6 h; log last sync and elapsed age. SNTP ignores leap seconds — accepted for a desk clock. HTTP Date-header fallback is explicitly out of scope for v1 (§8, §10).
- On initial boot, show the no-time state defined in §4.6 until first successful sync; network connection alone does not imply valid time.
- On Wi-Fi loss, continue with the running system clock and indicate sync staleness.
- Without battery-backed RTC, a full power cycle while offline cannot guarantee correct time.

### 5.2 Nonblocking scheduler

| Work | Cadence |
|---|---|
| Scan/debounce buttons | 20 ms |
| Render/flush display changes | 100–250 ms |
| Blink separators and health indicators | 500 ms transitions |
| Re-evaluate time and LED policies | 1 s |
| Reconnect Wi-Fi | Backoff, asynchronous |
| SNTP refresh | 6 h target |
| Save settings | On committed changes only |

No blocking Wi-Fi loops or long delays in the main UI loop. Use a display framebuffer and send updates when necessary. The TM1638 bus is touched only from the main loop task; each display update is a single auto-increment burst writing all eight digit bytes plus both LED bytes, avoiding ghosting and partial frames.

### 5.3 Settings

NVS stores: brightness level, the selected world-market index (§4.3, default New York), display order, and work-hour boundaries. Wi-Fi credentials are not stored in NVS: they come from the uncommitted `.env` at build time (§4.6) and are never printed to serial logs. Settings carry a schema version; on mismatch or corruption, safe defaults are used. Writes occur only on committed changes (§4.5), never on UI refresh.

## 6. Delivery phases and Jira-style work items

> **Historical record.** The phase/task list below reflects the original v1
> dual-timezone (IST + ET) delivery plan and is kept for traceability. The
> current world-clock design is specified in §4 and §11; its timezone/DST
> correctness is covered by `test_world_markets` (a full-year POSIX-vs-IANA
> sweep across all eight markets), not the ET-specific items here.

### Phase 0 — Repository and specification

**Goal:** Make requirements testable before wiring.

- CLK-001: Create PlatformIO Arduino project for actual ESP32-S3-N16R8 board profile. **AC:** `pio run` succeeds and board configuration reports correct flash/PSRAM.
- CLK-002: Commit pin map, BOM, timezone behavior and UI tables. **AC:** Documentation matches approved design.
- CLK-003: Create unit-test scaffolding and CI/local test commands. **AC:** At least one host-side test executes successfully.

**Exit gate:** Project builds, requirements and hardware unknowns are recorded.

### Phase 1 — Electrical validation and TM1638 bring-up

- CLK-101: Inspect TM1638 module silkscreen/IC, verify connector pin order with continuity measurements, and record physical LED-to-digit adjacency (§4.4). **AC:** Documented pin order, operating voltage, and LED adjacency.
- CLK-102: Validate power distribution and logic translation. **AC:** No ESP32 pin exposed to >3.3 V; supply remains stable at full load.
- CLK-103: Implement basic TM1638 driver test. **AC:** Every digit and segment can be illuminated individually.
- CLK-104: Implement LED test. **AC:** D1–D8 each illuminate independently.
- CLK-105: Implement key scan test. **AC:** S1–S8 each register uniquely and reliably.
- CLK-106: Measure brightness/current behavior. **AC:** Stable at all supported brightness levels.

**Exit gate:** 8 digits + 8 LEDs + 8 buttons pass; safe electrical interface documented.

### Phase 2 — UTC and timezone engine

- CLK-201: Implement Wi-Fi station connection with DHCP and build-time credentials from `.env` (§4.6). **AC:** Device connects using credentials from `.env` and retries with backoff after reboot without freezing UI; empty credentials log and disable Wi-Fi. Done in v1.2.
- CLK-202: Implement SNTP with server rotation and backoff (§5.1) and valid-time state. **AC:** Initial sync recorded; invalid time never displayed as valid; retry backoff observable in diagnostics.
- CLK-203: Implement IST conversion. **AC:** UTC+05:30 correct around date boundaries.
- CLK-204: Implement ET conversion with DST. **AC:** Spring/fall transition tests pass across multiple years.
- CLK-205: Implement stale-sync and offline running clock. **AC:** Display advances without Wi-Fi after a successful sync.

**Exit gate:** UTC engine and timezone tests pass independently of display hardware.

### Phase 3 — Display and buttons (world clock)

- CLK-301: Implement 4+4 world-clock display: IST on digits 1–4 (fixed reference), selected market on digits 5–8. **AC:** Correct leading zeros; selected market persists across reboot (default New York). **DONE (v2.0).**
- CLK-303: Implement button scanning/debouncing for S1–S8 market select. **AC:** No duplicate presses or spurious events; press → visible response < 100 ms. **DONE (v2.0).**
- CLK-307: Implement LED minute timer (D1–D4, 15 s per LED, clock-aligned) + market binary selector (D5–D8, weights 8-4-2-1). **AC:** Timer fills/resets on the minute; binary matches the selected market. **DONE (v2.0).**
- CLK-302 / CLK-304 / CLK-305 / CLK-306 (decimal-point separators, brightness control, temporary date/seconds/diagnostics views, SETTINGS workflow): **deferred** (§10).

**Exit gate:** All eight switches have observable, documented actions.

### Phase 4 — Status LEDs and intelligence

- CLK-401: Implement local daytime rules. **AC:** D1/D3 switch exactly at configured boundaries.
- CLK-402: Implement work-hours and weekday rules. **AC:** D2/D4 follow each local zone's day and hour.
- CLK-403: Implement overlap calculation. **AC:** D5 lights only when both work windows are active.
- CLK-404: Implement ET DST status. **AC:** D6 follows ET DST transitions.
- CLK-405: Implement Wi-Fi and time-validity LEDs. **AC:** D7/D8 distinguish connected, disconnected, valid, stale and unsynchronized states.

**Exit gate:** Every LED is testable with simulated UTC and connectivity states.

### Phase 5 — Resilience, diagnostics and verification

- CLK-501: Implement NVS versioning/default recovery. **AC:** Settings survive reboot and corrupted entries fall back safely.
- CLK-502: Add watchdog and failure-state diagnostics. **AC:** Recovery from simulated network and driver failures is documented.
- CLK-503: Test offline boot, Wi-Fi drop, NTP outage, power interruption (including during a settings save) and reconnection. **AC:** No frozen UI or false healthy sync indicator; settings intact or safely defaulted after any power cut.
- CLK-504: Run 72-hour soak test. **AC:** No crashes, persistent display corruption, memory growth or stuck input states.
- CLK-505: Record firmware version, build instructions and acceptance evidence. **AC:** Reproducible clean build and signed-off test matrix.

**Exit gate:** Ready for daily desk use.

### Phase 6 — Enclosure and final assembly

- CLK-601: Measure board outlines, button travel, mounting holes and viewing angle. **AC:** Dimensioned enclosure drawing.
- CLK-602: Provide cutouts for USB/power, display, LEDs and eight buttons. **AC:** All controls accessible without PCB strain.
- CLK-603: Add IST/ET labeling and insulation/strain relief. **AC:** Clear labels and no exposed conductors.
- CLK-604: Repeat full function and thermal tests in enclosure. **AC:** No overheating, brownouts or button interference.

**Exit gate:** Finished physical product.

## 7. Test matrix

> **Historical record.** The IST/ET scenarios below are the original v1
> baseline. Current DST correctness for all eight markets is covered by
> `test_world_markets` (full-year sweep), and LED/button/display behavior by
> `test_led_policy`, `test_button_state` and `test_display_format`.

| Test | Expected outcome |
|---|---|
| IST 23:59 -> 00:00 | Date changes correctly without ET corruption |
| ET midnight | ET date changes independently of IST |
| US spring-forward | ET skips nonexistent 02:xx hour correctly |
| US fall-back | ET repeats 01:xx hour with correct DST status |
| Wi-Fi lost after sync | Clock continues, D7 off, sync status ages |
| Cold boot with no Wi-Fi | Invalid-time indication, no fabricated time |
| NTP service unavailable | Retry without UI lockup; status degrades |
| All keys rapid/long presses | No stuck key or duplicate events |
| Brightness extremes | All digits/LEDs remain stable |
| 72-hour continuous operation | No crash or persistent rendering defects |
| Power-cycle with settings saved | Settings restored; time re-synchronized |
| Power-cut during settings save | Settings intact or safely defaulted; no NVS corruption |
| Factory reset | Defaults restored, Wi-Fi credentials cleared, provisioning re-entered |
| Injected-UTC time travel across all US DST transitions 2024–2035 | ET conversion, D6 and date views correct at every transition |
| Button press → visible response | Under 100 ms |
| Time tick → display update | Under 250 ms |
| Cold boot, no Wi-Fi (display check) | `--------` shown per §4.6; no plausible digits |

Host-side timezone tests must be re-run on target once per release: ESP32 newlib and host libc can differ in `localtime` edge behavior (covered by CLK-503/504).

## 8. Dependencies, risks and mitigations

| Risk | Mitigation |
|---|---|
| TM1638 clone pinout differs | Inspect actual board before wiring |
| 5 V TM1638 DIO damages ESP32 | Validate bidirectional level shifting or qualified 3.3 V operation |
| Decimal points not where expected | Hardware test; support plain HHMMHHMM |
| ESP32-S3 board has reserved pins | Confirm exact board schematic before GPIO assignment |
| Market DST rule errors | Regression tests across spring/fall transitions and year boundaries (`test_world_markets`) |
| Offline reboot has no accurate time | Display invalid state; future DS3231 option |
| LED/button conflicts with TM1638 scanning | Use vetted driver and hardware tests |
| Display flicker from network tasks | Nonblocking design and framebuffer |
| Dedicated supply insufficient | Load test with all LEDs and segments active |
| NTP (UDP/123) blocked on guest/corporate networks | Documented v1 limitation: clock runs on last sync or shows no-time state; HTTP Date fallback deferred (§10) |
| TM1638 clone brightness/current variance | CLK-106 measures on the actual module; brightness range set from measurement, not datasheet |
| 5 V rail sag during Wi-Fi TX burst with all segments + LEDs lit | CLK-102/106 load-test both simultaneously; reputable supply, short wiring |

## 9. Implementation order and immediate next steps

1. Photograph both sides of the actual TM1638 PCB and ESP32-S3 board; verify the exact header labeling and board pinout.
2. Confirm dedicated 5 V supply connector and measure voltage under load.
3. Select and test safe logic interfacing before any ESP32 connection.
4. Initialize the PlatformIO repository and run the Phase 1 hardware diagnostic firmware.
5. Only after hardware passes, implement UTC, timezone rules and display state machine.

**Definition of done:** A safe, standalone, stable world clock that continuously shows IST and the selected market, uses every button and LED, handles DST correctly, and clearly reports network/time validity without relying on a backend.

## 10. Deferred and candidate enhancements (post-v1)

- Brightness control via buttons (S5/S6) and the SETTINGS workflow (§4.5) — deferred; brightness is adjustable from the service page (§11).
- Temporary views: date, SECONDS, diagnostics (long S4), Wi-Fi/status snapshot (long S8).
- Display-order swap (IST/market left-right) and a persisted order setting.
- Daytime / work-hours LED policy (the old D1–D6 meanings) — replaced in v2.0 by the minute timer + market binary.
- Additional or user-configurable markets beyond the fixed eight (§4.3).
- SoftAP/captive-portal Wi-Fi provisioning (replaced for now by build-time `.env` + DHCP).
- 12/24-hour format with a defined AM/PM presentation policy.
- DS3231 RTC for accuracy across power cycles while offline.
- HTTP Date-header time fallback for NTP-blocked networks.
- Alarms, audio, mobile app, remote backend (out of scope per §1).

## 11. Local service web page (v2.1)

A lightweight HTTP server (`src/web/ServiceServer`, Arduino `WebServer`)
exposes servicing and administration on **port 8888**. The dedicated port
leaves room for future optimizations and integrating additional devices.

**Dashboard (`GET /`, auto-refresh 2 s):** uptime, free heap, chip temperature,
reset reason, Wi-Fi (state/RSSI/IP/MAC), NTP sync state + age, IST and selected
market times, module-2 mode/state/phase, brightness, firmware build. Backed by
`GET /api/status`.

**Live button monitors:** `GET /api/keys` and `GET /api/keys2` polled every
300 ms; each of S1–S8 on either module lights up while pressed, so buttons can
be verified without disassembly.

**Actions (`POST`):**

| Endpoint | Effect |
|---|---|
| `/api/selftest` | Module 1: all 8 digits (`8`) + all 8 LEDs for 3 s |
| `/api/selftest2` | Module 2: same pattern, separate window (v2.4) |
| `/api/m2?op=…[&preset=N]` | Module-2 timer controls: `stopwatch`, `countdown`, `pomodoro`, `cycle`, `toggle`, `cancel`; optional `preset` (countdown 0–7, pomodoro 0–2) (v2.4) |
| `/api/resync` | Force an immediate NTP sync (bypasses the backoff window) |
| `/api/reboot` | `ESP.restart()` after the response flushes |
| `/api/factory-reset` | Wipe NVS settings, restore defaults (§4.5 fields) |
| `/api/brightness?level=0-3` | Display brightness (panel shows 4 levels), persisted; applies to BOTH modules via `applyBrightness` |
| `/api/market?index=0-7` | Select market, persisted (`saveMarket`) |

The page is a single embedded HTML/JS document (dark theme, no external
assets). The server runs from `loop()` via `handleClient()` and never blocks
the clock; the self-test and forced-resync states are polled by the existing
render/NTP loop. Brightness and market reuse the same NVS keys and persistence
path as the physical buttons, so the two input methods stay consistent.

**Known fix (v2.1):** NVS settings were written with `putUInt` but read with
`getUChar`; the type mismatch made `getUChar` return defaults, so market and
brightness silently failed to survive a reboot. Reads now use `getUInt` to
match the writes (`SettingsStore::load`).

## 12. Module 2 — timers and date display (v2.3)

A second TM1638 module joins the same ESP32. It shares module 1's CLK/DIO
bus and gets its own STB line, so the two modules never contend (the firmware
serializes all bus access). Pins: **STB=GPIO15, CLK=GPIO16, DIO=GPIO17**
(module 1 keeps GPIO 4/5/6). Both modules share the NVS brightness level.

**Modes.** Module 2 idles on the IST **date** (`YYYY.MM.DD`, dots as
separators; dashes until the first NTP sync). Its eight keys drive the timers
and the shared brightness.

| Key | Action |
|---|---|
| S1 | Stopwatch — fresh start, `HH.MM.SS.CC` |
| S2 | Countdown — arm the current preset |
| S3 | Pomodoro — arm (idle shows the work preset) |
| S4 | Cycle preset (only while not running) |
| S5 | Start / pause-resume |
| S6 | Reset / cancel → back to date |
| S7 | Brightness − (both modules, persisted) |
| S8 | Brightness + (both modules, persisted) |

**Presets.** Countdown: 1, 5, 10, 15, 25, 30, 45, 60 minutes. Pomodoro:
25/5, 50/10, 90/20 (work/break minutes); phases alternate automatically and
carry leftover time across boundaries so a long stall never desyncs the cycle.

**Time format.** `HH.MM.SS.CC` where CC is centiseconds (00–99); hours clamp
at 99. Timing is drift-free: stopwatch/countdown/pomodoro are pure state
machines over an injected `millis()` base (wrap-safe), host-tested in
`test_timer_core`.

**Module-2 LEDs.** Stopwatch → minute progress on D1–D4 (same 15 s blink style
as module 1). Countdown → an 8-LED progress bar (D1–D8 fill as time elapses);
on completion all eight blink at 1 Hz for ~5 s, then it returns to the date.
Pomodoro → work progress fills D1–D4, break progress fills D5–D8
(`TimerLedPolicy`, host-tested in `test_timer_led_policy`).

**Refresh.** Module 2 repaints at ~50 ms while a timer mode is active (the
centisecond digits need it) and at the normal 200 ms otherwise; frame dedup
keeps the bus quiet. Module 1 (world clock) is unaffected.
