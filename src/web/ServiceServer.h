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
        std::function<void()> startSelfTest;     // 3 s all-segments/LEDs pattern
        std::function<void()> forceResync;       // queue an immediate NTP sync
        std::function<void()> factoryReset;      // clear NVS, restore defaults
        std::function<void(int)> setMarket;      // index 0-7 (S1..S8)
        std::function<void(int)> setBrightness;  // level 0-7
        std::function<std::uint8_t()> readKeys;  // live key mask, bit (n-1)=Sn
        std::function<String()> statusJson;       // dashboard status snapshot
    };

    void begin(const Actions& actions);
    void handleClient();  // call from loop(); non-blocking
    void stop() { server_.stop(); }

private:
    void handleKeys();
    void handleReboot();

    WebServer server_ = WebServer(8888);
    Actions actions_;
};

}  // namespace wc