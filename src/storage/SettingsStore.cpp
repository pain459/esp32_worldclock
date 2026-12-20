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

    // NOTE: keys are written via putUInt (uint32); reads must use getUInt so
    // the NVS types match. getUChar/getBool on a uint32 key silently returns
    // the default (type mismatch), which broke market persistence across
    // reboots.
    settings_.brightness = static_cast<uint8_t>(
        prefs_.getUInt("bri", app::DEFAULT_BRIGHTNESS));
    if (settings_.brightness > static_cast<uint8_t>(app::MAX_BRIGHTNESS)) {
        settings_.brightness = app::DEFAULT_BRIGHTNESS;  // stale NVS from 0-7 era
    }
    settings_.istFirst = prefs_.getBool("ord", true);
    settings_.workStart = static_cast<uint8_t>(
        prefs_.getUInt("wst", app::WORK_HOUR_START));
    settings_.workEnd = static_cast<uint8_t>(
        prefs_.getUInt("wen", app::WORK_HOUR_END));
    const uint32_t mkt = prefs_.getUInt("mkt", 7);
    settings_.market = (mkt < 8) ? static_cast<uint8_t>(mkt) : 7;  // guard corrupt NVS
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

void SettingsStore::resetToDefaults() {
    settings_ = ClockSettings{};
    prefs_.begin(kNamespace, /*readonly=*/false);
    prefs_.clear();  // wipe every key in the namespace
    prefs_.putUInt("ver", kSchemaVersion);
    prefs_.end();
}

void SettingsStore::persist(const char* key, uint32_t value) {
    prefs_.begin(kNamespace, /*readonly=*/false);
    prefs_.putUInt(key, value);
    prefs_.end();
}

}  // namespace wc
