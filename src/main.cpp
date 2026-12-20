#include <Arduino.h>

#include "AppConfig.h"
#include "BoardConfig.h"
#include "RetryPolicy.h"
#include "hardware/Tm1638Adapter.h"
#include "network/NtpSync.h"
#include "network/WifiManager.h"
#include "storage/SettingsStore.h"
#include "time/TimezoneService.h"
#include "time/UtcClock.h"
#include "ui/DisplayRenderer.h"

// Phase 1/3 increment: TM1638 dual-clock display (CLK-103/301 support).
// Shows IST HHMM + ET HHMM once time is valid; '-' dashes before that
// (plan §4.6). Wi-Fi/SNTP engine unchanged; credentials from .env, DHCP.
// Credentials are never logged (plan §5.3).

static wc::SettingsStore gSettings;
static wc::WifiManager gWifi;
static wc::NtpSync gNtp;
static wc::UtcClock gClock;
static wc::Tm1638Adapter gDisplay;
static const wc::TimezoneService gIst(wc::TimezoneService::istPosixTz());
static const wc::TimezoneService gEt(wc::TimezoneService::etPosixTz());

static std::uint8_t gFrame[16];
static bool gFrameValid = false;
static uint32_t gNtpAttempts = 0;
static std::int64_t gNextNtpTryUtc = 0;
static uint32_t gLastStatusMs = 0;
static uint32_t gLastRenderMs = 0;
static bool gWifiEnabled = false;

static void updateDisplay(std::int64_t nowUtc) {
    std::uint8_t next[16];
    if (gClock.state(nowUtc) == wc::SyncState::kNeverSynced) {
        wc::DisplayRenderer::renderNoTime(next);
    } else {
        const wc::ZoneTime ist = gIst.toZone(nowUtc);
        const wc::ZoneTime et = gEt.toZone(nowUtc);
        wc::DisplayRenderer::renderDual(ist, et, next);
    }
    if (!gFrameValid || memcmp(next, gFrame, sizeof(next)) != 0) {
        memcpy(gFrame, next, sizeof(next));
        gFrameValid = true;
        gDisplay.writeFrame(gFrame);
    }
}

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
    Serial.println("esp32_worldclock: Phase 1/3 build (TM1638 display + Wi-Fi/SNTP)");
    Serial.printf("Flash: %u bytes, PSRAM: %u bytes\n",
                  (unsigned)ESP.getFlashChipSize(), (unsigned)ESP.getPsramSize());

    // Hold the board's built-in RGB LED off (reserved for a future plan).
#ifdef RGB_BUILTIN
    neopixelWrite(RGB_BUILTIN, 0, 0, 0);
#endif

    gSettings.load();
    gDisplay.begin(board::PIN_TM1638_STB, board::PIN_TM1638_CLK,
                   board::PIN_TM1638_DIO);
    gDisplay.setBrightness(gSettings.settings().brightness);
    updateDisplay(wc::UtcClock::nowUtc());  // initial frame (no-time dashes)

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
                    Serial.println("ntp: sync OK");
                } else {
                    const uint32_t delaySec = wc::backoffDelaySec(gNtpAttempts++);
                    gNextNtpTryUtc = now + delaySec;
                    Serial.printf("ntp: sync failed; retry in %u s\n",
                                  static_cast<unsigned>(delaySec));
                }
            }
        }
    }

    const uint32_t ms = millis();
    if (ms - gLastRenderMs >= app::DISPLAY_REFRESH_MS) {
        gLastRenderMs = ms;
        updateDisplay(wc::UtcClock::nowUtc());
    }
    if (ms - gLastStatusMs >= 10000) {
        gLastStatusMs = ms;
        printStatus(wc::UtcClock::nowUtc());
    }
    delay(20);  // button-scan cadence per plan §5.2 (buttons arrive next increment)
}
