#pragma once

#include <cstdint>

// Board: ESP32-S3-N16R8 dev board + TM1638 8-digit/8-key/8-LED module.
// Pin plan: dual_timezone_clock_plan.md §3.2.
//
// Pin rationale: GPIO 4/5/6 are not strapping pins on the ESP32-S3
// (strapping: GPIO 0, 3, 45, 46), not USB (GPIO 19/20) and not flash
// (GPIO 26-32). GPIO 33-37 are consumed by octal PSRAM on R8 modules.
// Verify against the actual board silkscreen during CLK-101.

namespace board {

// TM1638 interface (3-wire: STB/CLK/DIO)
constexpr int PIN_TM1638_STB = 4;
constexpr int PIN_TM1638_CLK = 5;
constexpr int PIN_TM1638_DIO = 6;

// TM1638 module 2 (timers/date display). CLK/DIO share module 1's bus;
// each module responds only when its own STB is low, and the firmware
// serializes all bus access, so there is no contention.
constexpr int PIN_TM1638_2_STB = 15;
constexpr int PIN_TM1638_2_CLK = 16;
constexpr int PIN_TM1638_2_DIO = 17;

// Serial console
constexpr uint32_t SERIAL_BAUD = 115200;

}  // namespace board
