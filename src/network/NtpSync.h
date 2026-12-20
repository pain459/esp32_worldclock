#pragma once

#include <cstdint>

#include "time/UtcClock.h"
#include <WiFi.h>
#include <WiFiUdp.h>

namespace wc {

// SNTP client (plan §5.1, CLK-202): rotates across servers, validates the
// answer, sets the system clock, and records sync time in UtcClock.
// Target-only (uses WiFiUdp); policy constants are in AppConfig.h.
class NtpSync {
public:
    // Try each server once (rotating start index). On the first valid
    // answer: set system time and mark the clock synced. Returns true
    // on success. Blocking for up to ~kResponseTimeoutMs per server.
    bool syncOnce(UtcClock& clock);

    static constexpr const char* kServers[] = {
        "pool.ntp.org",
        "time.cloudflare.com",
        "time.google.com",
    };
    static constexpr size_t kServerCount = sizeof(kServers) / sizeof(kServers[0]);

private:
    static constexpr uint32_t kResponseTimeoutMs = 3000;
    // Sanity window: 2020-01-01 .. 2100-01-01 (rejects bogus answers).
    static constexpr std::int64_t kMinEpoch = 1577836800;
    static constexpr std::int64_t kMaxEpoch = 4107158400;

    bool queryServer(const IPAddress& ip, std::int64_t& epochOut);

    uint32_t serverIndex_ = 0;
    WiFiUDP udp_;
};

}  // namespace wc
