#include "ui/LedPolicy.h"

namespace wc {

namespace {
// Number of minute-timer LEDs lit (completed + leader) for a given second:
// 0-14s ->1, 15-29s ->2, 30-44s ->3, 45-59s ->4.
std::uint8_t litCount(std::uint8_t secInMinute) {
    std::uint8_t lit = static_cast<std::uint8_t>(secInMinute / 15) + 1;
    return lit > 4 ? 4 : lit;
}
}  // namespace

std::uint8_t LedPolicy::minuteTimerSteadyBits(std::uint8_t secInMinute) {
    // Completed blocks only: bits 0..(lit-2). At lit=1 this is 0 (no steady yet).
    const std::uint8_t n = litCount(secInMinute);
    return static_cast<std::uint8_t>((1u << (n - 1)) - 1);
}

std::uint8_t LedPolicy::minuteTimerLeaderBit(std::uint8_t secInMinute) {
    // The current block's LED: bit (lit-1). This is the one that blinks.
    const std::uint8_t n = litCount(secInMinute);
    return static_cast<std::uint8_t>(1u << (n - 1));
}

std::uint8_t LedPolicy::marketBits(std::uint8_t marketNumber) {
    // D5=8 D6=4 D7=2 D8=1 -> bitmap bits 4,5,6,7 respectively.
    std::uint8_t b = 0;
    b |= static_cast<std::uint8_t>(((marketNumber >> 3) & 1u) << 4);  // D5 = 8
    b |= static_cast<std::uint8_t>(((marketNumber >> 2) & 1u) << 5);  // D6 = 4
    b |= static_cast<std::uint8_t>(((marketNumber >> 1) & 1u) << 6);  // D7 = 2
    b |= static_cast<std::uint8_t>((marketNumber & 1u) << 7);         // D8 = 1
    return b;
}

std::uint8_t LedPolicy::compute(std::uint8_t secInMinute, std::uint8_t marketNumber,
                                bool blinkOn) {
    std::uint8_t b = minuteTimerSteadyBits(secInMinute);
    if (blinkOn) {
        b |= minuteTimerLeaderBit(secInMinute);
    }
    b |= marketBits(marketNumber);
    return b;
}

}  // namespace wc