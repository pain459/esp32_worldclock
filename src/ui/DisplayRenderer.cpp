#include "ui/DisplayRenderer.h"

namespace wc {

namespace {

// 7-segment font: bit0=a bit1=b bit2=c bit3=d bit4=e bit5=f bit6=g.
constexpr std::uint8_t kDigitSeg[10] = {
    0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f,
};
constexpr std::uint8_t kDash = 0x40;  // segment g only
constexpr std::uint8_t kBlank = 0x00;

}  // namespace

std::uint8_t DisplayRenderer::digitSegment(char d) {
    if (d >= '0' && d <= '9') {
        return kDigitSeg[d - '0'];
    }
    if (d == '-') {
        return kDash;
    }
    return kBlank;
}

void DisplayRenderer::hhmmToSegments(int hour, int minute, std::uint8_t out[4]) {
    out[0] = digitSegment(static_cast<char>('0' + hour / 10));
    out[1] = digitSegment(static_cast<char>('0' + hour % 10));
    out[2] = digitSegment(static_cast<char>('0' + minute / 10));
    out[3] = digitSegment(static_cast<char>('0' + minute % 10));
}

void DisplayRenderer::renderDual(const ZoneTime& ist, const ZoneTime& market,
                                 std::uint8_t frame[16]) {
    std::uint8_t seg[4];
    hhmmToSegments(ist.hour, ist.minute, seg);
    for (int i = 0; i < 4; ++i) {
        frame[2 * i] = seg[i];
    }
    hhmmToSegments(market.hour, market.minute, seg);
    for (int i = 0; i < 4; ++i) {
        frame[2 * (4 + i)] = seg[i];
    }
    // Decimal point separates hours from minutes on each side: HH.MM HH.MM.
    // The dot is bit7 of the digit's segment byte, on the second digit.
    frame[2] |= kDotBit;   // IST: after the second (hours) digit
    frame[10] |= kDotBit;  // market: after the second (hours) digit
    for (int i = 1; i < 16; i += 2) {
        frame[i] = 0x00;  // LED bytes; LedPolicy owns them later
    }
}

void DisplayRenderer::renderNoTime(std::uint8_t frame[16]) {
    for (int i = 0; i < 8; ++i) {
        frame[2 * i] = kDash;
    }
    for (int i = 1; i < 16; i += 2) {
        frame[i] = 0x00;
    }
}

void DisplayRenderer::applyLedBitmap(std::uint8_t ledBitmap, std::uint8_t frame[16]) {
    // LED D(i+1) lives at grid index 2*i+1; its byte's bit0 is the LED state.
    for (int i = 0; i < 8; ++i) {
        frame[2 * i + 1] = ((ledBitmap >> i) & 0x01) ? 0x01 : 0x00;
    }
}

}  // namespace wc
