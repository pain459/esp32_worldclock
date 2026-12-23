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
#include "timer/PomodoroEngine.h"
#include "timer/TimerCore.h"
#include "timer/TimerLedPolicy.h"
#include "ui/ButtonController.h"
#include "ui/DisplayRenderer.h"
#include "ui/LedPolicy.h"
#include "web/ServiceServer.h"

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
static wc::Tm1638Adapter gDisplay2;  // module 2: timers + date (shared CLK/DIO bus)
static wc::ButtonController gButtons;
static wc::ButtonController gButtons2;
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
static wc::ServiceServer gServer;
static uint32_t gSelfTestUntilMs = 0;  // display self-test window (service page)
static bool gForceResync = false;      // one-shot NTP resync requested from web

// --- Module 2: timers + date display ---
enum class M2Mode { kDate, kStopwatch, kCountdown, kPomodoro };
static constexpr std::uint32_t kCountdownPresetsMin[8] = {1, 5, 10, 15, 25, 30, 45, 60};

static M2Mode gM2Mode = M2Mode::kDate;
static std::uint8_t gCdPreset = 0;  // countdown preset index (minutes table above)
static std::uint8_t gPomPreset = 0;  // pomodoro preset index (PomodoroEngine::kPresets)
static wc::Stopwatch gStopwatch;
static wc::Countdown gCountdown;
static wc::PomodoroEngine gPomodoro;
static std::uint8_t gFrame2[16];
static bool gFrame2Valid = false;
static uint32_t gCdDoneMs = 0;  // countdown finish blink window start (0 = inactive)
static uint32_t gLastM2RenderMs = 0;
static uint32_t gSelfTest2UntilMs = 0;  // module-2 display self-test window

static void sendFrame2(std::uint8_t next[16]) {
    // NOTE: sizeof(gFrame2), not sizeof(next) — array parameters decay to
    // pointers (see the sendFrame gotcha).
    if (!gFrame2Valid || memcmp(next, gFrame2, sizeof(gFrame2)) != 0) {
        memcpy(gFrame2, next, sizeof(gFrame2));
        gFrame2Valid = true;
        gDisplay2.writeFrame(gFrame2);
    }
}

// Brightness is a shared setting: persist it and apply to BOTH modules.
// Used by module-2 S7/S8 and the service-page slider. The panel renders only
// 4 distinguishable levels, so the range is 0..app::MAX_BRIGHTNESS (3).
static void applyBrightness(int level) {
    if (level < 0) {
        level = 0;
    }
    if (level > app::MAX_BRIGHTNESS) {
        level = app::MAX_BRIGHTNESS;
    }
    const std::uint8_t lvl = static_cast<std::uint8_t>(level);
    gSettings.saveBrightness(lvl);
    gDisplay.setBrightness(lvl);
    gDisplay2.setBrightness(lvl);
}

// --- Module-2 operations, shared by physical keys S1-S6 and the web UI ---

static void m2Stopwatch(uint32_t ms) {  // S1: fresh start
    gM2Mode = M2Mode::kStopwatch;
    gCdDoneMs = 0;
    gStopwatch.start(ms);
}

// Arm the countdown; presetIndex < 0 keeps the current preset.
static void m2CountdownArm(int presetIndex) {
    if (presetIndex >= 0) {
        if (presetIndex > 7) {
            presetIndex = 7;
        }
        gCdPreset = static_cast<std::uint8_t>(presetIndex);
    }
    gM2Mode = M2Mode::kCountdown;
    gCdDoneMs = 0;
    gCountdown.arm(static_cast<std::uint64_t>(kCountdownPresetsMin[gCdPreset]) * 60000);
}

// Arm the pomodoro; presetIndex < 0 keeps the current preset.
static void m2PomodoroArm(int presetIndex) {
    if (presetIndex >= 0) {
        if (presetIndex >= wc::PomodoroEngine::kPresetCount) {
            presetIndex = wc::PomodoroEngine::kPresetCount - 1;
        }
        gPomPreset = static_cast<std::uint8_t>(presetIndex);
    }
    gM2Mode = M2Mode::kPomodoro;
    gCdDoneMs = 0;
    gPomodoro.stop();
    gPomodoro.selectPreset(gPomPreset);
}

static void m2CyclePreset() {  // S4: next preset (only while not running)
    if (gM2Mode == M2Mode::kCountdown && !gCountdown.running()) {
        m2CountdownArm((gCdPreset + 1) % 8);
    } else if (gM2Mode == M2Mode::kPomodoro &&
               gPomodoro.phase() == wc::PomodoroEngine::Phase::kIdle) {
        m2PomodoroArm((gPomPreset + 1) % wc::PomodoroEngine::kPresetCount);
    }
}

static void m2Toggle(uint32_t ms) {  // S5: start / pause-resume
    if (gM2Mode == M2Mode::kStopwatch) {
        gStopwatch.toggle(ms);
    } else if (gM2Mode == M2Mode::kCountdown) {
        gCountdown.toggle(ms);
    } else if (gM2Mode == M2Mode::kPomodoro) {
        if (gPomodoro.phase() == wc::PomodoroEngine::Phase::kIdle) {
            gPomodoro.start(ms);
        } else {
            gPomodoro.togglePause(ms);
        }
    }
}

static void m2Cancel() {  // S6: reset/cancel -> back to date
    gM2Mode = M2Mode::kDate;
    gCdDoneMs = 0;
    gStopwatch.reset();
    gCountdown.reset();
    gPomodoro.stop();
}

// Module-2 key events (debounced, one short press each):
//   S1 stopwatch | S2 countdown | S3 pomodoro | S4 cycle preset
//   S5 start/pause-resume | S6 reset/cancel -> date
//   S7 brightness down | S8 brightness up (both modules)
static void handleM2Keys(std::uint8_t events, uint32_t ms) {
    if (!events) {
        return;
    }
    for (int i = 0; i < 8; ++i) {
        if (!(events & (1u << i))) {
            continue;
        }
        switch (i) {
            case 0: m2Stopwatch(ms); break;
            case 1: m2CountdownArm(-1); break;
            case 2: m2PomodoroArm(-1); break;
            case 3: m2CyclePreset(); break;
            case 4: m2Toggle(ms); break;
            case 5: m2Cancel(); break;
            case 6: applyBrightness(static_cast<int>(gSettings.settings().brightness) - 1); break;
            case 7: applyBrightness(static_cast<int>(gSettings.settings().brightness) + 1); break;
        }
    }
}

static void updateModule2(uint32_t ms) {
    std::uint8_t frame[16];
    std::uint8_t leds = 0;
    if (static_cast<int32_t>(ms - gSelfTest2UntilMs) < 0) {
        // Service self-test for module 2: all segments + decimal points and
        // all 8 LEDs for ~3 s. Overrides the normal frame while active.
        for (int i = 0; i < 8; ++i) {
            frame[2 * i] = 0xff;      // all segments + decimal point lit
            frame[2 * i + 1] = 0x01;  // LED byte bit0 = lit
        }
        sendFrame2(frame);
        return;
    }
    switch (gM2Mode) {
        case M2Mode::kDate: {
            if (gClock.state(wc::UtcClock::nowUtc()) == wc::SyncState::kNeverSynced) {
                wc::DisplayRenderer::renderNoTime(frame);  // dashes until sync
                break;
            }
            const wc::ZoneTime ist = gIst.toZone(wc::UtcClock::nowUtc());
            wc::DisplayRenderer::renderDate(ist.year, ist.month, ist.day, frame);
            break;  // LEDs off in date mode
        }
        case M2Mode::kStopwatch: {
            const std::uint64_t elapsed = gStopwatch.elapsedMs(ms);
            wc::DisplayRenderer::renderTimer(elapsed, frame);
            // Minute progress on D1-D4, same 15 s style as module 1.
            const std::uint64_t sec = elapsed / 1000;
            leds = wc::LedPolicy::minuteTimerSteadyBits(static_cast<std::uint8_t>(sec % 60));
            if ((ms / 500) & 1u) {
                leds |= wc::LedPolicy::minuteTimerLeaderBit(static_cast<std::uint8_t>(sec % 60));
            }
            break;
        }
        case M2Mode::kCountdown: {
            const std::uint64_t total = gCountdown.totalMs();
            const std::uint64_t remaining = gCountdown.remainingMs(ms);
            // Running and hit zero: stop and start the 5 s finish blink.
            if (gCountdown.running() && remaining == 0) {
                gCountdown.toggle(ms);  // pause at zero
                gCdDoneMs = ms;
            }
            wc::DisplayRenderer::renderTimer(remaining, frame);
            if (gCdDoneMs != 0) {
                if (ms - gCdDoneMs >= 5000) {
                    gM2Mode = M2Mode::kDate;  // blink window over -> date
                    gCdDoneMs = 0;
                    gCountdown.reset();
                    return;
                }
                leds = ((ms / 500) & 1u) ? 0xFF : 0x00;  // all LEDs blink 1 Hz
            } else {
                leds = wc::TimerLedPolicy::countdownProgress(total - remaining, total);
            }
            break;
        }
        case M2Mode::kPomodoro: {
            gPomodoro.poll(ms);  // advance phase transitions
            const wc::PomodoroEngine::Phase phase = gPomodoro.phase();
            const std::uint64_t total = gPomodoro.phaseTotalMs();
            const std::uint64_t remaining = gPomodoro.phaseRemainingMs(ms);
            wc::DisplayRenderer::renderTimer(remaining, frame);
            leds = wc::TimerLedPolicy::pomodoroProgress(phase, total - remaining, total);
            break;
        }
    }
    wc::DisplayRenderer::applyLedBitmap(leds, frame);
    sendFrame2(frame);
}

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
    if (static_cast<int32_t>(millis() - gSelfTestUntilMs) < 0) {
        // Service self-test: all segments ('8') + all 8 LEDs for ~3 s, so dead
        // digits/LEDs are visible. Overrides the normal frame while active.
        for (int i = 0; i < 8; ++i) {
            next[2 * i] = 0xff;      // all segments + decimal point lit
            next[2 * i + 1] = 0x01;  // LED byte bit0 = lit
        }
        sendFrame(next);
        return;
    }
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
    Serial.printf(" heap=%u", static_cast<unsigned>(ESP.getFreeHeap()));
    const std::int64_t age = gClock.syncAgeSec(now);
    if (age >= 0) {
        Serial.printf(" age=%llds", static_cast<long long>(age));
    }
    Serial.println();
}

static String fmtHM(const wc::ZoneTime& z) {
    char buf[6];
    snprintf(buf, sizeof(buf), "%02d:%02d", z.hour, z.minute);
    return String(buf);
}

static const char* resetReasonName(esp_reset_reason_t r) {
    switch (r) {
        case ESP_RST_POWERON: return "poweron";
        case ESP_RST_EXT: return "external-pin";
        case ESP_RST_SW: return "software";
        case ESP_RST_PANIC: return "panic";
        case ESP_RST_INT_WDT: return "interrupt-watchdog";
        case ESP_RST_TASK_WDT: return "task-watchdog";
        case ESP_RST_WDT: return "watchdog";
        case ESP_RST_BROWNOUT: return "brownout";
        case ESP_RST_DEEPSLEEP: return "deepsleep";
        default: return "other";
    }
}

// Dashboard snapshot for GET /api/status (service page).
static String statusJson() {
    const std::int64_t now = wc::UtcClock::nowUtc();
    const wc::SyncState sync = gClock.state(now);
    const std::int64_t age = gClock.syncAgeSec(now);
    const wc::ZoneTime ist = gIst.toZone(now);
    const wc::ZoneTime mkt = gMarkets[gMarket]->toZone(now);

    String j = F("{\"uptimeSec\":");
    j += String(millis() / 1000);
    j += F(",\"freeHeap\":");
    j += String(ESP.getFreeHeap());
    j += F(",\"tempC\":");
    j += String(temperatureRead(), 1);
    j += F(",\"resetReason\":\"");
    j += resetReasonName(esp_reset_reason());
    j += F("\",\"wifi\":{\"connected\":");
    j += gWifi.connected() ? "true" : "false";
    j += F(",\"rssi\":");
    j += String(gWifi.rssi());
    j += F(",\"ip\":\"");
    j += WiFi.localIP().toString();
    j += F("\",\"mac\":\"");
    j += WiFi.macAddress();
    j += F("\"},\"ntp\":{\"synced\":");
    j += (sync != wc::SyncState::kNeverSynced) ? "true" : "false";
    j += F(",\"state\":\"");
    j += (sync == wc::SyncState::kFresh)
             ? "fresh"
             : ((sync == wc::SyncState::kStale) ? "stale" : "never");
    if (age >= 0) {
        j += F("\",\"ageSec\":");
        j += String(static_cast<long long>(age));
    }
    j += F("},\"clock\":{\"ist\":\"");
    j += fmtHM(ist);
    j += F("\",\"marketName\":\"");
    j += wc::kMarkets[gMarket].name;
    j += F("\",\"marketTime\":\"");
    j += fmtHM(mkt);
    j += F("\"},\"market\":{\"index\":");
    j += String(gMarket);
    j += F(",\"name\":\"");
    j += wc::kMarkets[gMarket].name;
    j += F("\"},\"brightness\":");
    j += String(gSettings.settings().brightness);
    j += F(",\"m2\":{\"mode\":\"");
    j += (gM2Mode == M2Mode::kStopwatch)
              ? "stopwatch"
              : ((gM2Mode == M2Mode::kCountdown) ? "countdown"
                                                 : ((gM2Mode == M2Mode::kPomodoro)
                                                        ? "pomodoro"
                                                        : "date"));
    j += F("\",\"running\":");
    const bool m2Running = (gM2Mode == M2Mode::kStopwatch && gStopwatch.running())
                               || (gM2Mode == M2Mode::kCountdown && gCountdown.running())
                               || (gM2Mode == M2Mode::kPomodoro && gPomodoro.running());
    j += m2Running ? "true" : "false";
    j += F(",\"countdownPreset\":");
    j += String(kCountdownPresetsMin[gCdPreset]);
    j += F(",\"pomodoroPreset\":");
    j += String(static_cast<int>(gPomPreset) + 1);  // 1-based: 25/5, 50/10, 90/20
    j += F(",\"phase\":\"");
    switch (gPomodoro.phase()) {
        case wc::PomodoroEngine::Phase::kWork:
            j += "work";
            break;
        case wc::PomodoroEngine::Phase::kBreak:
            j += "break";
            break;
        default:
            j += "idle";
            break;
    }
    j += F("\"}");  // close phase value + m2 object
    j += F(",\"fw\":\"world-clock 2.4.1 (built ");
    j += __DATE__;
    j += F(")\"}");
    return j;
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

    // Module 2: timers + date. Shares the CLK/DIO bus; own STB line.
    gDisplay2.begin(board::PIN_TM1638_2_STB, board::PIN_TM1638_2_CLK,
                    board::PIN_TM1638_2_DIO);
    gDisplay2.setBrightness(gSettings.settings().brightness);
    updateModule2(millis());  // initial frame: date

    if (WIFI_SSID[0] == '\0') {
        Serial.println("No Wi-Fi credentials in .env; Wi-Fi disabled");
    } else {
        gWifiEnabled = true;
        Serial.printf("Connecting to Wi-Fi '%s' (DHCP)\n", WIFI_SSID);
        gWifi.begin(WIFI_SSID, WIFI_PASS);
    }

    // Service/admin web page (plan §11): status dashboard, live button
    // monitor, display self-test, market/brightness controls, resync, reboot,
    // factory reset. Served on port 8888.
    wc::ServiceServer::Actions actions;
    actions.startSelfTest = []() {
        gSelfTestUntilMs = millis() + 3000;
        Serial.println("svc: module 1 self-test (3 s)");
    };
    actions.startSelfTest2 = []() {
        gSelfTest2UntilMs = millis() + 3000;
        Serial.println("svc: module 2 self-test (3 s)");
    };
    actions.forceResync = []() {
        gForceResync = true;
        Serial.println("svc: NTP resync requested");
    };
    actions.factoryReset = []() {
        gSettings.resetToDefaults();
        gMarket = gSettings.settings().market;
        applyBrightness(static_cast<int>(gSettings.settings().brightness));
        updateDisplay(wc::UtcClock::nowUtc());
        Serial.println("svc: factory reset (defaults restored)");
    };
    actions.setMarket = [](int index) {
        if (index < 0 || index >= wc::kMarketCount) {
            return;
        }
        gMarket = static_cast<std::uint8_t>(index);
        gSettings.saveMarket(static_cast<std::uint8_t>(index));
        Serial.printf("svc: market -> %s\n", wc::kMarkets[index].name);
        updateDisplay(wc::UtcClock::nowUtc());
    };
    actions.setBrightness = [](int level) {
        if (level < 0 || level > app::MAX_BRIGHTNESS) {
            return;
        }
        applyBrightness(level);  // persists + applies to both modules
    };
    actions.readKeys = []() { return gDisplay.readKeys(); };
    actions.readKeys2 = []() { return gDisplay2.readKeys(); };
    // Module-2 timer controls over HTTP: same operations as physical keys
    // S1-S6, so both input paths stay in one place.
    actions.m2Action = [](int op, int preset) {
        const uint32_t ms = millis();
        switch (op) {
            case wc::ServiceServer::kM2Stopwatch:
                m2Stopwatch(ms);
                break;
            case wc::ServiceServer::kM2Countdown:
                m2CountdownArm(preset);
                break;
            case wc::ServiceServer::kM2Pomodoro:
                m2PomodoroArm(preset);
                break;
            case wc::ServiceServer::kM2CyclePreset:
                m2CyclePreset();
                break;
            case wc::ServiceServer::kM2Toggle:
                m2Toggle(ms);
                break;
            case wc::ServiceServer::kM2Cancel:
                m2Cancel();
                break;
            default:
                break;
        }
    };
    actions.statusJson = statusJson;
    gServer.begin(actions);
    Serial.println("svc: service web page on port 8888 (http://<device-ip>:8888/)");
}

void loop() {
    gServer.handleClient();

    if (gWifiEnabled) {
        gWifi.poll();

        if (gWifi.connected()) {
            const std::int64_t now = wc::UtcClock::nowUtc();
            // Forced resync (service page) tries immediately, ignoring the
            // backoff window; a failure falls back to normal backoff.
            if ((gClock.syncDue(now) && now >= gNextNtpTryUtc) || gForceResync) {
                if (gNtp.syncOnce(gClock)) {
                    gNtpAttempts = 0;
                    gForceResync = false;
                    gNextNtpTryUtc = now + app::NTP_RESYNC_INTERVAL_S;
                    Serial.println("ntp: sync OK");
                } else {
                    const uint32_t delaySec = wc::backoffDelaySec(gNtpAttempts++);
                    gNextNtpTryUtc = now + delaySec;
                    gForceResync = false;  // one-shot; backoff gates the retry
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

    // Module 2: timer + date keys. Refresh at 50 ms while a timer mode is
    // active (centisecond digits need it), 200 ms otherwise (date is static).
    const std::uint8_t keys2 = gDisplay2.readKeys();
    const std::uint8_t events2 = gButtons2.poll(keys2, ms);
    handleM2Keys(events2, ms);
    const uint32_t m2Interval =
        (gM2Mode != M2Mode::kDate) ? 50 : app::DISPLAY_REFRESH_MS;
    if (ms - gLastM2RenderMs >= m2Interval) {
        gLastM2RenderMs = ms;
        updateModule2(ms);
    }

    if (ms - gLastStatusMs >= 10000) {
        gLastStatusMs = ms;
        printStatus(wc::UtcClock::nowUtc());
        // Heap guard: any leak can drain the heap until some allocation
        // asserts and aborts. Reboot deliberately at a safe margin instead —
        // the clock re-syncs NTP within ~15 s of boot. (The 2026-12 soak-test
        // leak was TimezoneService's per-call setenv; fixed, see Fix note.)
        const std::uint32_t heap = ESP.getFreeHeap();
        if (heap < app::HEAP_GUARD_BYTES) {
            Serial.printf("heap guard: free heap %u < %u bytes; restarting\n",
                          static_cast<unsigned>(heap),
                          static_cast<unsigned>(app::HEAP_GUARD_BYTES));
            ESP.restart();
        }
    }
    delay(20);  // button-scan cadence per plan §5.2
}