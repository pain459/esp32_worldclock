#pragma once

#include <cstdint>
#include <string>

#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

namespace wc {

enum class WifiState {
    kIdle,
    kConnecting,
    kConnected,
    kFailed,        // retry scheduled (backoff)
    kProvisioningAp,
};

// Wi-Fi connectivity + first-boot provisioning (plan §4.6, CLK-201).
// Target-only (Arduino WiFi stack). Non-blocking: poll() from the main loop.
class WifiManager {
public:
    void begin(const std::string& ssid, const std::string& pass);
    WifiState poll();
    WifiState state() const { return state_; }
    bool connected() const;
    int rssi() const;
    static const char* stateName(WifiState s);

    // Provisioning: SoftAP "WorldClock-Setup" + captive portal.
    void startProvisioningAp();
    void handlePortal();  // call every loop while AP is active
    // Returns true once when credentials were submitted via the portal.
    bool takeSavedCreds(std::string& ssid, std::string& pass);

private:
    static constexpr const char* kApSsid = "WorldClock-Setup";
    static constexpr uint32_t kConnectTimeoutMs = 15000;

    void scheduleRetry();
    void servePortalForm();
    void handlePortalSave();

    std::string ssid_;
    std::string pass_;
    WifiState state_ = WifiState::kIdle;
    uint32_t startedAtMs_ = 0;
    uint32_t retryAtMs_ = 0;
    uint32_t failCount_ = 0;
    bool apActive_ = false;
    bool credsSaved_ = false;
    std::string savedSsid_;
    std::string savedPass_;
    DNSServer dns_;
    WebServer server_{80};
};

}  // namespace wc
