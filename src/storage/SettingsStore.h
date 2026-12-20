#pragma once

#include <cstdint>
#include <string>

#include "AppConfig.h"
#include <Preferences.h>

namespace wc {

// Persisted configuration (plan §4.5, §5.3). NVS namespace "clockcfg".
// Wi-Fi credentials are NOT stored here: they come from the build-time
// .env (uncommitted) via scripts/env_flags.py.
struct ClockSettings {
    uint8_t brightness = app::DEFAULT_BRIGHTNESS;
    bool istFirst = true;  // display order: left zone
    uint8_t workStart = app::WORK_HOUR_START;
    uint8_t workEnd = app::WORK_HOUR_END;
    // Selected world-market clock (index 0-7 -> S1..S8). Default New York (7).
    uint8_t market = 7;
};

class SettingsStore {
public:
    // Load settings; on missing/corrupt/schema mismatch, keep defaults.
    void load();

    const ClockSettings& settings() const { return settings_; }

    void saveBrightness(uint8_t level);
    void saveMarket(uint8_t index);  // persists selected market (0-7)

    // Wipe NVS and restore in-memory defaults (service page factory reset).
    void resetToDefaults();

private:
    static constexpr uint32_t kSchemaVersion = 1;
    static constexpr const char* kNamespace = "clockcfg";

    void persist(const char* key, uint32_t value);

    ClockSettings settings_;
    Preferences prefs_;
};

}  // namespace wc
