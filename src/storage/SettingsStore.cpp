#include "storage/SettingsStore.h"

#include <Arduino.h>

namespace wc {

void SettingsStore::load() {
    prefs_.begin(kNamespace, /*readonly=*/false);

    const uint32_t version = prefs_.getUInt("ver", 0);
    if (version != kSchemaVersion) {
        // Missing or stale schema: reset to defaults and re-tag.
        settings_ = ClockSettings{};
        prefs_.putUInt("ver", kSchemaVersion);
        prefs_.end();
        return;
    }

    settings_.wifiSsid = prefs_.getString("ssid", "").c_str();
    settings_.wifiPass = prefs_.getString("pass", "").c_str();
    settings_.brightness = prefs_.getUChar("bri", app::DEFAULT_BRIGHTNESS);
    settings_.istFirst = prefs_.getBool("ord", true);
    settings_.workStart = prefs_.getUChar("wst", app::WORK_HOUR_START);
    settings_.workEnd = prefs_.getUChar("wen", app::WORK_HOUR_END);
    prefs_.end();
}

void SettingsStore::saveWifi(const std::string& ssid, const std::string& pass) {
    settings_.wifiSsid = ssid;
    settings_.wifiPass = pass;
    prefs_.begin(kNamespace, /*readonly=*/false);
    prefs_.putString("ssid", ssid.c_str());
    prefs_.putString("pass", pass.c_str());
    prefs_.end();
}

void SettingsStore::saveBrightness(uint8_t level) {
    settings_.brightness = level;
    persist("bri", static_cast<uint32_t>(level));
}

void SettingsStore::persist(const char* key, const char* value) {
    prefs_.begin(kNamespace, /*readonly=*/false);
    prefs_.putString(key, value);
    prefs_.end();
}

void SettingsStore::persist(const char* key, uint32_t value) {
    prefs_.begin(kNamespace, /*readonly=*/false);
    prefs_.putUInt(key, value);
    prefs_.end();
}

}  // namespace wc
