#pragma once

#include <cstdint>

#include "time/TimezoneService.h"

namespace wc {

// Pure display logic for the TM1638 8-digit module (plan §4, §5).
//
// Frame layout = the chip's 16-byte display RAM, in address order:
//   even indices 0,2,...,14 -> digit segment bytes, index 0 = leftmost digit
//   odd  indices 1,3,...,15 -> LED bytes (bit0 = LED state)
// Segment bit order: bit0=a bit1=b bit2=c bit3=d bit4=e bit5=f bit6=g bit7=dp.
//
// No hardware dependency: host-testable (test_display_format).

class DisplayRenderer {
public:
    // Decimal-point separator bit (bit7 of a digit's segment byte).
    static constexpr std::uint8_t kDotBit = 0x80;

    // Segment encoding for '0'-'9', '-' (middle bar) and anything else (blank).
    static std::uint8_t digitSegment(char d);

    // 24-hour HH MM (with leading zeros) into 4 segment bytes.
    static void hhmmToSegments(int hour, int minute, std::uint8_t out[4]);

    // World-clock display: IST HH.MM on digits 0-3, selected market HH.MM on
    // digits 4-7 (decimal point separates hours from minutes). LEDs are
    // cleared here; LedPolicy composes them before the frame is sent.
    static void renderDual(const ZoneTime& ist, const ZoneTime& market,
                           std::uint8_t frame[16]);

    // No-time state (plan §4.6, AC 12): all eight digits show '-'.
    static void renderNoTime(std::uint8_t frame[16]);

    // Module-2 timer display: HH.MM.SS.CC (centiseconds 00-99) on all eight
    // digits, with dots separating the four groups. Hours clamp at 99.
    static void renderTimer(std::uint64_t ms, std::uint8_t frame[16]);

    // Module-2 idle display: YYYY.MM.DD on all eight digits.
    static void renderDate(int year, int month, int day, std::uint8_t frame[16]);

    // Apply an 8-LED bitmap (bit i = LED D(i+1)) to the frame's odd (LED)
    // bytes. D1..D8 map to grid indices 1,3,...,15 (bit0 of each byte).
    static void applyLedBitmap(std::uint8_t ledBitmap, std::uint8_t frame[16]);
};

}  // namespace wc
