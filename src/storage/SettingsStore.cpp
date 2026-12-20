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

    settings_.brightness = prefs_.getUChar("bri", app::DEFAULT_BRIGHTNESS);
    settings_.istFirst = prefs_.getBool("ord", true);
    settings_.workStart = prefs_.getUChar("wst", app::WORK_HOUR_START);
    settings_.workEnd = prefs_.getUChar("wen", app::WORK_HOUR_END);
    const uint8_t mkt = prefs_.getUChar("mkt", 7);
    settings_.market = (mkt < 8) ? mkt : 7;  // guard against corrupt NVS
    prefs_.end();
}

void SettingsStore::saveMarket(uint8_t index) {
    if (index >= 8) {
        index = 7;
    }
    settings_.market = index;
    persist("mkt", static_cast<uint32_t>(index));
}

void SettingsStore::saveBrightness(uint8_t level) {
    settings_.brightness = level;
    persist("bri", static_cast<uint32_t>(level));
}

void SettingsStore::persist(const char* key, uint32_t value) {
    prefs_.begin(kNamespace, /*readonly=*/false);
    prefs_.putUInt(key, value);
    prefs_.end();
}

}  // namespace wc
