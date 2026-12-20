#include <Arduino.h>

#include "AppConfig.h"
#include "BoardConfig.h"
#include "RetryPolicy.h"
#include "network/NtpSync.h"
#include "network/WifiManager.h"
#include "storage/SettingsStore.h"
#include "time/UtcClock.h"

// Phase 2 build: Wi-Fi + SNTP + sync-state tracking (CLK-201, CLK-202,
// partial CLK-205). Display/buttons land in Phase 1/3 firmware.
// Serial status every 10 s; credentials are never logged (plan §5.3).

static wc::SettingsStore gSettings;
static wc::WifiManager gWifi;
static wc::NtpSync gNtp;
static wc::UtcClock gClock;

static uint32_t gNtpAttempts = 0;
static std::int64_t gNextNtpTryUtc = 0;
static uint32_t gLastStatusMs = 0;

static void printStatus(std::int64_t now) {
    const wc::SyncState sync = gClock.state(now);
    const char* syncName = sync == wc::SyncState::kFresh
                               ? "fresh"
                               : (sync == wc::SyncState::kStale ? "stale" : "never");
    Serial.printf("status: wifi=%s", wc::WifiManager::stateName(gWifi.state()));
    if (gWifi.connected()) {
        Serial.printf(" rssi=%d", gWifi.rssi());
    }
    Serial.printf(" sync=%s", syncName);
    const std::int64_t age = gClock.syncAgeSec(now);
    if (age >= 0) {
        Serial.printf(" age=%llds", static_cast<long long>(age));
    }
    Serial.println();
}

void setup() {
    Serial.begin(board::SERIAL_BAUD);
    delay(300);
    Serial.println();
    Serial.println("esp32_worldclock: Phase 2 build (Wi-Fi + SNTP)");
    Serial.printf("Flash: %u bytes, PSRAM: %u bytes\n",
                  (unsigned)ESP.getFlashChipSize(), (unsigned)ESP.getPsramSize());

    gSettings.load();
    if (!gSettings.hasWifi()) {
        Serial.println("No Wi-Fi credentials; starting provisioning AP");
        gWifi.startProvisioningAp();
    } else {
        Serial.printf("Connecting to Wi-Fi '%s'\n",
                      gSettings.settings().wifiSsid.c_str());
        gWifi.begin(gSettings.settings().wifiSsid, gSettings.settings().wifiPass);
    }
}

void loop() {
    gWifi.poll();
    gWifi.handlePortal();

    std::string ssid, pass;
    if (gWifi.takeSavedCreds(ssid, pass)) {
        Serial.printf("Provisioning saved: '%s'\n", ssid.c_str());
        gSettings.saveWifi(ssid, pass);
        gWifi.begin(ssid, pass);
    }

    if (gWifi.connected()) {
        const std::int64_t now = wc::UtcClock::nowUtc();
        if (gClock.syncDue(now) && now >= gNextNtpTryUtc) {
            if (gNtp.syncOnce(gClock)) {
                gNtpAttempts = 0;
                gNextNtpTryUtc = now + app::NTP_RESYNC_INTERVAL_S;
            } else {
                const uint32_t delaySec = wc::backoffDelaySec(gNtpAttempts++);
                gNextNtpTryUtc = now + delaySec;
                Serial.printf("ntp: sync failed; retry in %u s\n",
                              static_cast<unsigned>(delaySec));
            }
        }
    }

    if (millis() - gLastStatusMs >= 10000) {
        gLastStatusMs = millis();
        printStatus(wc::UtcClock::nowUtc());
    }
    delay(200);
}
