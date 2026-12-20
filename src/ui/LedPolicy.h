#pragma once

#include <cstdint>

namespace wc {

// LED composition for the TM1638 8-LED row (world-clock plan §4.4).
//
//   D1-D4 (bits 0-3): minute timer. One LED "fills" every 15 s. The most
//                      recent (leading) LED BLINKS (~1 Hz) to mark the passing
//                      seconds; earlier LEDs stay steadily lit. All four lit
//                      marks a completed minute, then it resets to D1.
//   D5-D8 (bits 4-7): selected market number in binary, weights D5=8 D6=4
//                      D7=2 D8=1 (MSB->LSB). Steady - persistent selector.
//
// Pure / host-testable (env:native).
class LedPolicy {
public:
    // Steady minute-timer bits: LEDs whose 15 s block already completed
    // (D1..D(lit-1)). The leader is NOT included here.
    static std::uint8_t minuteTimerSteadyBits(std::uint8_t secInMinute);

    // The leading minute-timer LED bit (the one that blinks); bit (lit-1).
    static std::uint8_t minuteTimerLeaderBit(std::uint8_t secInMinute);

    // Market-selector bits (D5-D8) for market number 1-8 (binary 8-4-2-1).
    static std::uint8_t marketBits(std::uint8_t marketNumber);

    // Full 8-LED bitmap: steady timer + (leader when blinkOn) + market selector.
    static std::uint8_t compute(std::uint8_t secInMinute, std::uint8_t marketNumber,
                                bool blinkOn);
};

}  // namespace wc