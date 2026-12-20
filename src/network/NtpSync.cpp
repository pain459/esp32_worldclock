#include "network/NtpSync.h"

#include <Arduino.h>
#include <WiFi.h>
#include <sys/time.h>

namespace wc {

bool NtpSync::syncOnce(UtcClock& clock) {
    for (size_t i = 0; i < kServerCount; ++i) {
        const uint32_t idx = (serverIndex_ + i) % kServerCount;
        const char* host = kServers[idx];
        IPAddress ip;
        if (!WiFi.hostByName(host, ip)) {
            Serial.printf("ntp: DNS failed for %s\n", host);
            continue;
        }
        std::int64_t epoch = 0;
        if (queryServer(ip, epoch)) {
            struct timeval tv{};
            tv.tv_sec = static_cast<time_t>(epoch);
            settimeofday(&tv, nullptr);
            clock.markSynced(epoch);
            serverIndex_ = (idx + 1) % kServerCount;
            Serial.printf("ntp: synced from %s (epoch %lld)\n", host,
                          static_cast<long long>(epoch));
            return true;
        }
        Serial.printf("ntp: no valid answer from %s\n", host);
    }
    return false;
}

bool NtpSync::queryServer(const IPAddress& ip, std::int64_t& epochOut) {
    uint8_t packet[48] = {0};
    packet[0] = 0x1B;  // LI=0, VN=3, Mode=3 (client)

    udp_.beginPacket(ip, 123);
    udp_.write(packet, sizeof(packet));
    udp_.endPacket();

    const uint32_t deadline = millis() + kResponseTimeoutMs;
    bool ok = false;
    while (static_cast<int32_t>(millis() - deadline) < 0) {
        const int size = udp_.parsePacket();
        if (size >= 48) {
            uint8_t buf[48];
            if (udp_.read(buf, sizeof(buf)) >= 48) {
                // Transmit timestamp: bytes 40..43, seconds since 1900.
                const uint32_t secs = (static_cast<uint32_t>(buf[40]) << 24) |
                                      (static_cast<uint32_t>(buf[41]) << 16) |
                                      (static_cast<uint32_t>(buf[42]) << 8) |
                                      static_cast<uint32_t>(buf[43]);
                const std::int64_t epoch =
                    static_cast<std::int64_t>(secs) - 2208988800LL;
                if (epoch >= kMinEpoch && epoch <= kMaxEpoch) {
                    epochOut = epoch;
                    ok = true;
                }
            }
            break;
        }
        delay(10);
    }
    udp_.stop();
    return ok;
}

}  // namespace wc
