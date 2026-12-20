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
#include "time/WorldMarkets.h"
#include "ui/ButtonController.h"
#include "ui/DisplayRenderer.h"
#include "ui/LedPolicy.h"

// World-clock increment: IST stays fixed on the left; the right four digits
// show the world market selected by S1..S8 (persisted to NVS). LEDs:
//   D1-D4 = minute timer (one LED fills every 15 s, resets each minute),
//   D5-D8 = selected market number in binary (weights D5=8 D6=4 D7=2 D8=1).
// Wi-Fi/SNTP engine unchanged; credentials from .env, DHCP. Creds never logged.

static wc::SettingsStore gSettings;
static wc::WifiManager gWifi;
static wc::NtpSync gNtp;
static wc::UtcClock gClock;
static wc::Tm1638Adapter gDisplay;
static wc::ButtonController gButtons;
static const wc::TimezoneService gIst(wc::TimezoneService::istPosixTz());
static wc::TimezoneService* gMarkets[wc::kMarketCount] = {nullptr};

static std::uint8_t gMarket = 7;  // selected market index (0-7); loaded in setup
static std::uint8_t gFrame[16];
static bool gFrameValid = false;
static uint32_t gNtpAttempts = 0;
static std::int64_t gNextNtpTryUtc = 0;
static uint32_t gLastStatusMs = 0;
static uint32_t gLastRenderMs = 0;
static bool gWifiEnabled = false;

static void sendFrame(std::uint8_t next[16]) {
    // NOTE: use sizeof(gFrame), not sizeof(next) — `next` is an array parameter
    // that decays to a pointer, so sizeof(next) would be the pointer size (4).
    if (!gFrameValid || memcmp(next, gFrame, sizeof(gFrame)) != 0) {
        memcpy(gFrame, next, sizeof(gFrame));
        gFrameValid = true;
        gDisplay.writeFrame(gFrame);
    }
}

static void updateDisplay(std::int64_t nowUtc) {
    std::uint8_t next[16];
    const std::uint8_t marketNumber = static_cast<std::uint8_t>(gMarket + 1);  // 1-8
    if (gClock.state(nowUtc) == wc::SyncState::kNeverSynced) {
        wc::DisplayRenderer::renderNoTime(next);
        // No valid time yet: the minute timer is meaningless, so show only the
        // market selector (D5-D8).
        wc::DisplayRenderer::applyLedBitmap(wc::LedPolicy::marketBits(marketNumber), next);
    } else {
        const wc::ZoneTime ist = gIst.toZone(nowUtc);
        const wc::ZoneTime mkt = gMarkets[gMarket]->toZone(nowUtc);
        wc::DisplayRenderer::renderDual(ist, mkt, next);
        const std::uint8_t secInMinute = static_cast<std::uint8_t>(nowUtc % 60);
        // ~1 Hz blink (500 ms on / 500 ms off) for the leading minute-timer LED.
        const bool blinkOn = ((millis() / 500) & 1u) == 0;
        wc::DisplayRenderer::applyLedBitmap(
            wc::LedPolicy::compute(secInMinute, marketNumber, blinkOn), next);
    }
    sendFrame(next);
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
    Serial.printf(" sync=%s market=%s", syncName, wc::kMarkets[gMarket].name);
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
    Serial.println("esp32_worldclock: world-clock build (IST + market selector)");
    Serial.printf("Flash: %u bytes, PSRAM: %u bytes\n",
                  (unsigned)ESP.getFlashChipSize(), (unsigned)ESP.getPsramSize());

    // Hold the board's built-in RGB LED off (reserved for a future plan).
#ifdef RGB_BUILTIN
    neopixelWrite(RGB_BUILTIN, 0, 0, 0);
#endif

    for (int i = 0; i < wc::kMarketCount; ++i) {
        gMarkets[i] = new wc::TimezoneService(wc::kMarkets[i].posix);
    }

    gSettings.load();
    gMarket = gSettings.settings().market;

    gDisplay.begin(board::PIN_TM1638_STB, board::PIN_TM1638_CLK,
                   board::PIN_TM1638_DIO);
    gDisplay.setBrightness(gSettings.settings().brightness);
    updateDisplay(wc::UtcClock::nowUtc());  // initial frame (no-time dashes)
    Serial.printf("market: default %s\n", wc::kMarkets[gMarket].name);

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

    // Button scan: S1..S8 select the market. readKeys() packs bit (n-1)=Sn.
    const std::uint8_t keys = gDisplay.readKeys();
    const std::uint8_t events = gButtons.poll(keys, ms);
    if (events) {
        for (int i = 0; i < wc::kMarketCount; ++i) {
            if (events & (1u << i)) {
                gMarket = static_cast<std::uint8_t>(i);
                gSettings.saveMarket(i);
                Serial.printf("market: S%d -> %s\n", i + 1, wc::kMarkets[i].name);
                updateDisplay(wc::UtcClock::nowUtc());  // immediate feedback
            }
        }
    }

    if (ms - gLastRenderMs >= app::DISPLAY_REFRESH_MS) {
        gLastRenderMs = ms;
        updateDisplay(wc::UtcClock::nowUtc());
    }
    if (ms - gLastStatusMs >= 10000) {
        gLastStatusMs = ms;
        printStatus(wc::UtcClock::nowUtc());
    }
    delay(20);  // button-scan cadence per plan §5.2
}