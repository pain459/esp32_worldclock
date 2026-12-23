#pragma once

#include <cstdint>

// Wi-Fi credentials come from the uncommitted .env file, generated into
// .pio/env_config.h at build time (scripts/env_flags.py). Empty SSID ->
// firmware runs with Wi-Fi disabled.
#if __has_include("env_config.h")
#include "env_config.h"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASS
#define WIFI_PASS ""
#endif

// Application defaults — dual_timezone_clock_plan.md §4, §5.

namespace app {

// Timezones (plan §5.1): POSIX TZ strings behind TimezoneService.
constexpr const char* TZ_IST = "IST-5:30";                 // Asia/Kolkata
constexpr const char* TZ_ET = "EST5EDT,M3.2.0,M11.1.0";    // America/New_York

// UI timing (plan §4.3, §5.2)
constexpr uint32_t BUTTON_SCAN_MS = 20;
constexpr uint32_t DEBOUNCE_MS = 40;          // 30-50 ms band
constexpr uint32_t LONG_PRESS_MS = 800;
constexpr uint32_t DISPLAY_REFRESH_MS = 200;  // 100-250 ms band
constexpr uint32_t TEMP_VIEW_TIMEOUT_MS = 5000;
constexpr uint32_t SETTINGS_TIMEOUT_MS = 30000;

// Heap guard threshold: reboot deliberately below this free-heap margin so a
// leaking WiFi stack can never drive the system into an assert-panic reset.
constexpr uint32_t HEAP_GUARD_BYTES = 48 * 1024;

// Time policy (plan §5.1, §4.4)
constexpr uint32_t NTP_RESYNC_INTERVAL_S = 6 * 3600;   // 6 h target
constexpr uint32_t SYNC_STALE_AGE_S = 24 * 3600;       // D8 blink threshold
constexpr uint8_t WORK_HOUR_START = 9;                 // local, inclusive
constexpr uint8_t WORK_HOUR_END = 18;                  // local, exclusive

// Display defaults (plan §4.1)
// This panel renders only 4 distinguishable brightness steps, so the usable
// range is 0-3 even though the TM1638 command accepts 0-7.
constexpr int MAX_BRIGHTNESS = 3;
constexpr uint8_t DEFAULT_BRIGHTNESS = 2;  // middle of 0..MAX_BRIGHTNESS

}  // namespace app
