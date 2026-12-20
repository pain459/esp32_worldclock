#include <Arduino.h>

#include "AppConfig.h"
#include "BoardConfig.h"
#include "RetryPolicy.h"
#include "network/NtpSync.h"
#include "network/WifiManager.h"
#include "storage/SettingsStore.h"
#include "time/UtcClock.h"

// Phase 2 build: Wi-Fi (DHCP, credentials from build-time .env) + SNTP +
// sync-state tracking (CLK-201, CLK-202, partial CLK-205). No captive
// portal (plan v1.2 §4.6). The board's built-in RGB LED is held off until
// its future plan. Credentials are never logged (plan §5.3).

static wc::SettingsStore gSettings;
static wc::WifiManager gWifi;
static wc::NtpSync gNtp;
static wc::UtcClock gClock;

static uint32_t gNtpAttempts = 0;
static std::int64_t gNextNtpTryUtc = 0;
static uint32_t gLastStatusMs = 0;
static bool gWifiEnabled = false;

static void printStatus(std::int64_t now) {
    const wc::SyncState sync = gClock.state(now);
    const char* syncName = sync == wc::SyncState::kFresh
                               ? "fresh"
                               : (sync == wc::SyncState::kStale ? "stale" : "never");
    Serial.printf("status: wifi=%s", wc::WifiManager::stateName(gWifi.state()));
    if (gWifi.connected()) {
        Serial.printf(" rssi=%d ip=%s", gWifi.rssi(),
                      WiFi.localIP().toString().c_str());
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

    // Hold the board's built-in RGB LED off (reserved for a future plan).
#ifdef RGB_BUILTIN
    neopixelWrite(RGB_BUILTIN, 0, 0, 0);
#endif

    gSettings.load();
    if (WIFI_SSID[0] == '\0') {
        Serial.println("No Wi-Fi credentials in .env; Wi-Fi disabled");
    } else {
        gWifiEnabled = true;
        Serial.printf("Connecting to Wi-Fi '%s' (DHCP)\n", WIFI_SSID);
        gWifi.begin(WIFI_SSID, WIFI_PASS);
    }
}

void loop() {
    if (gWifiEnabled) {
        gWifi.poll();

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
    }

    if (millis() - gLastStatusMs >= 10000) {
        gLastStatusMs = millis();
        printStatus(wc::UtcClock::nowUtc());
    }
    delay(200);
}
