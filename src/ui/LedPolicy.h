#pragma once

#include <cstdint>

namespace wc {

// LED composition for the TM1638 8-LED row (revised world-clock plan).
//
//   D1-D4 (bits 0-3): minute timer - one LED fills every 15 s; all four lit
//                     at 45-59 s marks a completed minute, then it resets.
//   D5-D8 (bits 4-7): selected market number in binary, weights D5=8 D6=4
//                     D7=2 D8=1 (MSB->LSB, "computer-science order").
//
// Pure / host-testable (env:native).
class LedPolicy {
public:
    // Minute-timer bits (D1-D4) from seconds-into-minute (0-59).
    static std::uint8_t minuteTimerBits(std::uint8_t secInMinute);

    // Market-selector bits (D5-D8) for market number 1-8 (binary 8-4-2-1).
    static std::uint8_t marketBits(std::uint8_t marketNumber);

    // Full 8-LED bitmap: bit i = LED D(i+1).
    static std::uint8_t compute(std::uint8_t secInMinute, std::uint8_t marketNumber);
};

}  // namespace wc