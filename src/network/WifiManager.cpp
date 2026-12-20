#include "network/WifiManager.h"

#include <Arduino.h>

#include "RetryPolicy.h"

namespace wc {

void WifiManager::begin(const std::string& ssid, const std::string& pass) {
    ssid_ = ssid;
    pass_ = pass;
    failCount_ = 0;
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid_.c_str(), pass_.c_str());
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
        case WifiState::kProvisioningAp: return "ap";
    }
    return "?";
}

void WifiManager::startProvisioningAp() {
    WiFi.mode(WIFI_AP_STA);
    if (!WiFi.softAP(kApSsid)) {
        Serial.println("wifi: softAP failed");
        return;
    }
    dns_.start(53, "*", WiFi.softAPIP());
    server_.on("/", HTTP_GET, [this] { servePortalForm(); });
    server_.on("/save", HTTP_POST, [this] { handlePortalSave(); });
    server_.begin();
    apActive_ = true;
    state_ = WifiState::kProvisioningAp;
    Serial.printf("wifi: provisioning AP '%s' at %s\n", kApSsid,
                  WiFi.softAPIP().toString().c_str());
}

void WifiManager::handlePortal() {
    if (!apActive_) {
        return;
    }
    dns_.processNextRequest();
    server_.handleClient();
}

bool WifiManager::takeSavedCreds(std::string& ssid, std::string& pass) {
    if (!credsSaved_) {
        return false;
    }
    ssid = savedSsid_;
    pass = savedPass_;
    credsSaved_ = false;
    return true;
}

void WifiManager::servePortalForm() {
    server_.send(200, "text/html",
                 "<form method='POST' action='/save'>"
                 "<p>Wi-Fi SSID<br><input name='ssid'></p>"
                 "<p>Password<br><input name='pass' type='password'></p>"
                 "<button type='submit'>Save</button></form>");
}

void WifiManager::handlePortalSave() {
    const String ssid = server_.arg("ssid");
    const String pass = server_.arg("pass");
    if (ssid.length() == 0) {
        server_.send(400, "text/plain", "SSID required");
        return;
    }
    savedSsid_ = ssid.c_str();
    savedPass_ = pass.c_str();
    credsSaved_ = true;
    server_.send(200, "text/plain", "Saved. Device is connecting.");
    // Tear down the portal; the app picks up the credentials and connects.
    server_.stop();
    dns_.stop();
    WiFi.softAPdisconnect(false);
    apActive_ = false;
}

}  // namespace wc
