#pragma once

#include <cstdint>
#include <string>

#include <WiFi.h>

namespace wc {

enum class WifiState {
    kIdle,
    kConnecting,
    kConnected,
    kFailed,  // retry scheduled (backoff)
};

// Wi-Fi station connectivity (plan §5.3): credentials come from the
// build-time .env, addressing is DHCP (MAC-reserved fixed IP at the
// router). No captive portal in v1. Non-blocking: poll() from the loop.
class WifiManager {
public:
    void begin(const std::string& ssid, const std::string& pass);
    WifiState poll();
    WifiState state() const { return state_; }
    bool connected() const;
    int rssi() const;
    static const char* stateName(WifiState s);

private:
    static constexpr uint32_t kConnectTimeoutMs = 15000;

    void scheduleRetry();

    std::string ssid_;
    std::string pass_;
    WifiState state_ = WifiState::kIdle;
    uint32_t startedAtMs_ = 0;
    uint32_t retryAtMs_ = 0;
    uint32_t failCount_ = 0;
};

}  // namespace wc
