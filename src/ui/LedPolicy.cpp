#include "ui/LedPolicy.h"

namespace wc {

std::uint8_t LedPolicy::minuteTimerBits(std::uint8_t secInMinute) {
    // One more LED lit per completed 15 s block: 0-14s ->1, 15-29s ->2, ...
    std::uint8_t lit = static_cast<std::uint8_t>(secInMinute / 15) + 1;  // 1..4
    if (lit > 4) {
        lit = 4;
    }
    return static_cast<std::uint8_t>((1u << lit) - 1);  // bits 0..lit-1 = D1..D(lit)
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

std::uint8_t LedPolicy::compute(std::uint8_t secInMinute, std::uint8_t marketNumber) {
    return static_cast<std::uint8_t>(minuteTimerBits(secInMinute) | marketBits(marketNumber));
}

}  // namespace wc