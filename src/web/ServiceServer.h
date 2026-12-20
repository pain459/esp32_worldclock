#pragma once

#include <cstdint>
#include <functional>

#include <WString.h>
#include <WebServer.h>

namespace wc {

// Local service/admin web page (plan §11). Single-page dashboard + JSON API
// on port 8888. The dedicated port leaves room for future optimizations and
// integrating additional devices.
//
// Target-only (uses WebServer); excluded from the native host test build.
class ServiceServer {
public:
    // Callbacks supplied by main.cpp. Action handlers must be short; the HTTP
    // response is sent before slow work where needed (reboot).
    struct Actions {
        std::function<void()> startSelfTest;     // module 1: 3 s all-segments/LEDs
        std::function<void()> startSelfTest2;    // module 2: same pattern
        std::function<void()> forceResync;       // queue an immediate NTP sync
        std::function<void()> factoryReset;      // clear NVS, restore defaults
        std::function<void(int)> setMarket;      // index 0-7 (S1..S8)
        std::function<void(int)> setBrightness;  // level 0-7
        std::function<std::uint8_t()> readKeys;  // module 1 live key mask
        std::function<std::uint8_t()> readKeys2;  // module 2 live key mask
        std::function<String()> statusJson;       // dashboard status snapshot

        // Module-2 timer controls (same operations as physical keys S1-S6).
        // M2_OP_STOPWATCH/... are declared in the enum below; preset is the
        // countdown preset index 0-7 or pomodoro preset index 0-2, or -1 to
        // keep the current one.
        std::function<void(int, int)> m2Action;
    };

    // m2Action operation codes (mirror physical keys S1-S6 on module 2).
    enum M2Op {
        kM2Stopwatch = 0,  // S1: fresh start
        kM2Countdown = 1,  // S2: arm preset
        kM2Pomodoro = 2,   // S3: arm preset
        kM2CyclePreset = 3,  // S4
        kM2Toggle = 4,     // S5: start / pause-resume
        kM2Cancel = 5,     // S6: back to date
    };

    void begin(const Actions& actions);
    void handleClient();  // call from loop(); non-blocking
    void stop() { server_.stop(); }

private:
    void handleKeys(const std::function<std::uint8_t()>& readKeys);
    void handleReboot();

    WebServer server_ = WebServer(8888);
    Actions actions_;
};

}  // namespace wc