#include "network/WifiManager.h"

#include <Arduino.h>

#include "RetryPolicy.h"

namespace wc {

void WifiManager::begin(const std::string& ssid, const std::string& pass) {
    ssid_ = ssid;
    pass_ = pass;
    failCount_ = 0;
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid_.c_str(), pass_.c_str());  // DHCP by default
    startedAtMs_ = millis();
    state_ = WifiState::kConnecting;
}

WifiState WifiManager::poll() {
    switch (state_) {
        case WifiState::kConnecting: {
            const wl_status_t st = WiFi.status();
            if (st == WL_CONNECTED) {
                state_ = WifiState::kConnected;
                failCount_ = 0;
            } else if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL) {
                scheduleRetry();
            } else if (millis() - startedAtMs_ > kConnectTimeoutMs) {
                scheduleRetry();  // stuck in idle/association
            }
            break;
        }
        case WifiState::kFailed: {
            if (static_cast<int32_t>(millis() - retryAtMs_) >= 0) {
                WiFi.disconnect();
                WiFi.begin(ssid_.c_str(), pass_.c_str());
                startedAtMs_ = millis();
                state_ = WifiState::kConnecting;
            }
            break;
        }
        default:
            break;
    }
    return state_;
}

void WifiManager::scheduleRetry() {
    const uint32_t delaySec = backoffDelaySec(failCount_);
    failCount_++;
    retryAtMs_ = millis() + delaySec * 1000;
    state_ = WifiState::kFailed;
    Serial.printf("wifi: connect failed; retry in %u s\n",
                  static_cast<unsigned>(delaySec));
}

bool WifiManager::connected() const {
    return state_ == WifiState::kConnected && WiFi.status() == WL_CONNECTED;
}

int WifiManager::rssi() const {
    return connected() ? WiFi.RSSI() : 0;
}

const char* WifiManager::stateName(WifiState s) {
    switch (s) {
        case WifiState::kIdle: return "idle";
        case WifiState::kConnecting: return "connecting";
        case WifiState::kConnected: return "connected";
        case WifiState::kFailed: return "retrying";
    }
    return "?";
}

}  // namespace wc
