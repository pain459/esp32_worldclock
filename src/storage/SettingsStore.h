#pragma once

#include <cstdint>
#include <string>

#include "AppConfig.h"
#include <Preferences.h>

namespace wc {

// Persisted configuration (plan §4.5, §5.3). NVS namespace "clockcfg".
// Wi-Fi credentials are stored plaintext at rest by design (plan §5.3);
// never log them.
struct ClockSettings {
    std::string wifiSsid;
    std::string wifiPass;
    uint8_t brightness = app::DEFAULT_BRIGHTNESS;
    bool istFirst = true;  // display order: left zone
    uint8_t workStart = app::WORK_HOUR_START;
    uint8_t workEnd = app::WORK_HOUR_END;
};

class SettingsStore {
public:
    // Load settings; on missing/corrupt/schema mismatch, keep defaults.
    void load();

    const ClockSettings& settings() const { return settings_; }
    bool hasWifi() const { return !settings_.wifiSsid.empty(); }

    void saveWifi(const std::string& ssid, const std::string& pass);
    void saveBrightness(uint8_t level);

private:
    static constexpr uint32_t kSchemaVersion = 1;
    static constexpr const char* kNamespace = "clockcfg";

    void persist(const char* key, const char* value);
    void persist(const char* key, uint32_t value);

    ClockSettings settings_;
    Preferences prefs_;
};

}  // namespace wc
