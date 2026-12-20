# Dual-Timezone Smart Clock — Engineering Implementation Plan

**Version:** 1.2  
**Status:** Design baseline / implementation ready after hardware validation  
**Hardware:** ESP32-S3-N16R8 + TM1638 eight-digit, eight-key, eight-LED board  
**Default:** IST (`Asia/Kolkata`) and ET (`America/New_York`)  
**Power:** Dedicated regulated 5 V input  
**RTC:** Not included in v1  

### Changelog
- **v1.2 (2026-12-20):** Wi-Fi provisioning changed for the actual network setup: credentials via uncommitted `.env` injected at build time (`scripts/env_flags.py`), DHCP addressing (router reserves a fixed IP for the device MAC); captive portal removed (deferred, §10). Board built-in RGB LED held off at boot (§3.3). Settings no longer store Wi-Fi credentials (§5.3).
- **v1.1 (2026-12-20):** Resolved open design items — timezone mechanism fixed (POSIX TZ behind `TimezoneService`), 12/24-hour deferred out of v1 (S3 short-press repurposed to display-order swap), settings workflow and factory reset defined (§4.5), no-time/provisioning display states defined (§4.6), SECONDS digit layout fixed, NTP servers/backoff specified, level-shifting candidates named, TM1638 single-burst update rule added, latency acceptance criteria added, test matrix and risk table extended, deferred features collected in §10.
- **v1.0:** Initial design baseline.

## 1. Objective and scope

Build a self-contained desk clock displaying IST and US Eastern time simultaneously as `HHMM HHMM` on the eight-digit TM1638 module. Support daylight-saving changes automatically, eight independently controlled indicator LEDs, eight buttons, brightness control, temporary secondary views, and recovery from network failures. Run all logic on the ESP32-S3 without cloud or server dependencies.

### In scope
- Wi-Fi provisioning, SNTP time acquisition, UTC-based timekeeping, IANA-style timezone conversion including EST/EDT.
- Stable dual-zone display, button debouncing and long-press actions, LED state management, NVS configuration, diagnostics, watchdog and automated tests.
- Dedicated 5 V power distribution, logic-voltage compatibility validation, and eventual enclosure.

### Out of scope for v1
- Battery backup, DS3231 RTC, mobile application, remote backend, cloud services, alarms, audio, additional displays.

## 2. Acceptance criteria for the finished product

1. Both zones appear simultaneously in normal mode: default left four digits IST, right four digits ET, 24-hour time; display order is a persisted setting (S3 short-press swaps).
2. Correct conversion on both US daylight-saving transitions, including dates around the transition; never use a fixed IST–ET offset.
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

- Digits 1–4: IST `HHMM`.
- Digits 5–8: ET `HHMM`.
- Default 24-hour format with leading zeros.
- Decimal points may serve as separators **only if their physical positions and TM1638 mapping support it**. Otherwise display plain `HHMMHHMM` and use enclosure labels `IST` and `ET`.
- Physical zone labels should be printed/engraved near the digit groups; the 7-segment hardware cannot reliably spell full zone names.
- ET changes between EST and EDT according to `America/New_York`; the underlying UTC time remains continuous.

### 4.2 Modes

| Mode | Entry | Contents | Exit |
|---|---|---|---|
| DUAL | Default / S8 | IST HHMM + ET HHMM | Persistent |
| IST_DATE | S1 | IST date in unambiguous 8-digit format `YYYYMMDD` | Auto-return after 5 s |
| ET_DATE | S2 | ET local date `YYYYMMDD` | Auto-return after 5 s |
| SECONDS | S4 | IST HHMMSS on digits 1–6; sync age in hours on digits 7–8 (00–99, clamped) | Auto-return after 5 s |
| DIAGNOSTICS | Long S4 | NTP age, Wi-Fi and firmware status through short numeric screens | S8 / timeout |
| SETTINGS | Long S7 | Local configuration workflow | Save/exit or timeout |

The seconds-mode layout in §4.2 is final; validate digit rendering against the actual module during CLK-103. Never imply the board can show letters it cannot render.

### 4.3 Button mapping

| Button | Short press | Long press |
|---|---|---|
| S1 | IST date | IST zone selection (future-enabled setting) |
| S2 | ET date | ET zone selection (future-enabled setting) |
| S3 | Swap left/right zone order (persisted) | Reserved (future 12/24 h) |
| S4 | Temporary seconds view | Diagnostics |
| S5 | Decrease brightness | Minimum brightness |
| S6 | Increase brightness | Maximum brightness |
| S7 | Cycle temporary views | Settings |
| S8 | Return to dual clock | Wi-Fi/status view |

**Behavior:** debounce 30–50 ms, long press threshold 800 ms, no repeated long-press events, button events queued independently of display refresh. 12/24-hour format is deferred to post-v1 (§10): with four digits per zone there is no room for an unambiguous AM/PM marker, so v1 is 24-hour only. S8 long-press shows a quick status snapshot — sync age in hours (4 digits) and Wi-Fi RSSI in dBm (e.g. `-45`); S4 long-press runs the full diagnostics cycle.

### 4.4 LED mapping

| LED | Meaning | ON condition | OFF / fault behavior |
|---|---|---|---|
| D1 | IST daytime | IST local time 06:00–17:59 | Otherwise off |
| D2 | IST working hours | IST Mon–Fri 09:00–17:59 | Otherwise off |
| D3 | ET daytime | ET local time 06:00–17:59 | Otherwise off |
| D4 | ET working hours | ET Mon–Fri 09:00–17:59 | Otherwise off |
| D5 | Work-hours overlap | Both D2 and D4 true | Otherwise off |
| D6 | ET DST | ET currently in EDT | Off in EST |
| D7 | Wi-Fi | Connected | Off when disconnected |
| D8 | UTC time validity | Solid if sync age <= 24 h; slow blink if older but valid | Off if never synchronized |

Daytime is clock-based, not astronomical sunrise/sunset. Work-hours are configurable and do not automatically exclude holidays. The LED behaviors for invalid time take precedence over calendar-dependent meanings: D1–D6 off until UTC is valid. Verify physical LED-to-digit adjacency during CLK-101: on the standard TM1638 layout, D3/D4 (ET indicators) sit over digit positions 3–4, which are IST digits in the default order. Document the mismatch; do not move LED meanings to fix cosmetics.

### 4.5 Settings workflow (SETTINGS mode)

- Entry: long-press S7. Fields cycle with S7 in fixed order: brightness (1–8) → display order (IST–ET / ET–IST) → work-hours start (0–23) → work-hours end (0–23) → factory reset.
- Adjust: S5/S6 decrease/increase (or toggle). Factory reset: S6 selects `RESET?`, S8 confirms, S4 cancels.
- Exit: S8 saves and exits; 30 s inactivity timeout exits without saving uncommitted changes.
- Writes: changes are staged in RAM; a single NVS write occurs on save/timeout (satisfies AC 8 — no flash writes on UI refresh). Wi-Fi re-provision writes credentials immediately via the WiFi stack.
- Settings carry a schema version; on mismatch or corruption, safe defaults are used (CLK-501).

### 4.6 No-time and network-credential states

- No valid UTC time: all eight digits show `-` (`--------`); D1–D6 off; D7 reflects Wi-Fi state (AC 7/12).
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

NVS stores: brightness level, display order, work-hour boundaries, and zone identifiers (default IST/ET; exposed in the UI only when zone selection ships). Wi-Fi credentials are not stored in NVS: they come from the uncommitted `.env` at build time (§4.6) and are never printed to serial logs. Settings carry a schema version; on mismatch or corruption, safe defaults are used. Writes occur only on committed changes (§4.5), never on UI refresh.

## 6. Delivery phases and Jira-style work items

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

### Phase 3 — Display and buttons

- CLK-301: Implement 4+4 dual display with persisted order (default IST on digits 1–4, ET on digits 5–8). **AC:** Correct leading zeros; S3 short-press swaps order and the swap survives reboot.
- CLK-302: Verify decimal-point mapping. **AC:** Separator policy documented and flicker-free.
- CLK-303: Implement button scanning/debouncing. **AC:** No duplicate short presses or spurious long presses in repeated testing.
- CLK-304: Implement brightness control. **AC:** S5/S6 change levels and persist after reboot.
- CLK-305: Implement temporary date, seconds and diagnostics views. **AC:** Views return to DUAL after 5 s or S8.
- CLK-306: Implement the SETTINGS workflow (§4.5): field cycling, staged changes, single NVS write on exit/timeout, 30 s timeout, factory reset with confirmation. **AC:** Every §4.5 field is configurable; factory reset restores defaults (Wi-Fi credentials live in `.env` and are untouched) (pairs with CLK-501).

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
| ET DST rule errors | Regression tests across spring/fall transitions and year boundaries |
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

**Definition of done:** A safe, standalone, stable clock that continuously shows IST and ET, uses every button and LED, handles DST correctly, and clearly reports network/time validity without relying on a backend.

## 10. Deferred and candidate enhancements (post-v1)

- SoftAP/captive-portal Wi-Fi provisioning (replaced for now by build-time `.env` + DHCP).
- 12/24-hour format with a defined AM/PM presentation policy (S3 long-press reserved).
- Configurable zone selection (S1/S2 long-press) via a tz database behind `TimezoneService`.
- DS3231 RTC for accuracy across power cycles while offline.
- HTTP Date-header time fallback for NTP-blocked networks.
- Night auto-dim derived from the existing D1/D3 daytime policy.
- Alarms, audio, mobile app, remote backend (out of scope per §1).
