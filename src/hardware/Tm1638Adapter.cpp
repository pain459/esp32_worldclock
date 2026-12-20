#include "hardware/Tm1638Adapter.h"

#include <algorithm>

#include <Arduino.h>

namespace wc {

namespace {

// Bit-bang timing: ESP32-S3 GPIO writes are ~1 us, which keeps the clock
// well inside TM1638 limits; explicit microsecond gaps guard the read
// phase (datasheet Twait >= 2 us after the command's 8th clock edge).
constexpr uint32_t kBitDelayUs = 2;

constexpr std::uint8_t kCmdDataAutoInc = 0x40;
constexpr std::uint8_t kCmdReadKeys = 0x42;
constexpr std::uint8_t kCmdAddrBase = 0xC0;
constexpr std::uint8_t kCmdDispOff = 0x80;
constexpr std::uint8_t kCmdDispOnBase = 0x88;

}  // namespace

void Tm1638Adapter::begin(int stbPin, int clkPin, int dioPin) {
    stbPin_ = stbPin;
    clkPin_ = clkPin;
    dioPin_ = dioPin;
    pinMode(stbPin_, OUTPUT);
    pinMode(clkPin_, OUTPUT);
    pinMode(dioPin_, OUTPUT);
    digitalWrite(stbPin_, HIGH);
    digitalWrite(clkPin_, HIGH);
    digitalWrite(dioPin_, LOW);
    clear();
}

void Tm1638Adapter::writeByte(std::uint8_t b) {
    for (int i = 0; i < 8; ++i) {
        digitalWrite(clkPin_, LOW);
        digitalWrite(dioPin_, (b >> i) & 0x01 ? HIGH : LOW);  // LSB first
        delayMicroseconds(kBitDelayUs);
        digitalWrite(clkPin_, HIGH);
        delayMicroseconds(kBitDelayUs);
    }
}

std::uint8_t Tm1638Adapter::readByteRaw() {
    std::uint8_t b = 0;
    pinMode(dioPin_, INPUT);
    for (int i = 0; i < 8; ++i) {
        digitalWrite(clkPin_, LOW);
        delayMicroseconds(kBitDelayUs);
        if (digitalRead(dioPin_) == HIGH) {
            b |= static_cast<std::uint8_t>(1 << i);
        }
        digitalWrite(clkPin_, HIGH);
        delayMicroseconds(kBitDelayUs);
    }
    pinMode(dioPin_, OUTPUT);
    return b;
}

void Tm1638Adapter::clear() {
    std::uint8_t frame[1 + 1 + 16];
    frame[0] = kCmdDataAutoInc;
    frame[1] = kCmdAddrBase;  // address 0x00
    std::fill(frame + 2, frame + 18, 0);
    digitalWrite(stbPin_, LOW);
    for (int i = 0; i < 18; ++i) {
        writeByte(frame[i]);
    }
    digitalWrite(stbPin_, HIGH);
    setBrightness(7);  // sane default; app overrides from settings
}

void Tm1638Adapter::setBrightness(std::uint8_t level) {
    if (level > 7) {
        level = 7;
    }
    digitalWrite(stbPin_, LOW);
    writeByte(static_cast<std::uint8_t>(kCmdDispOnBase | level));
    digitalWrite(stbPin_, HIGH);
}

void Tm1638Adapter::displayOff() {
    digitalWrite(stbPin_, LOW);
    writeByte(kCmdDispOff);
    digitalWrite(stbPin_, HIGH);
}

void Tm1638Adapter::writeFrame(const std::uint8_t grid[16]) {
    std::uint8_t frame[1 + 1 + 16];
    frame[0] = kCmdDataAutoInc;
    frame[1] = kCmdAddrBase;
    for (int i = 0; i < 16; ++i) {
        // Digit bytes live at even grid indices, LED bytes at odd ones.
        // Reversal flips digit order (and LED order) for modules whose
        // address 0 is the rightmost digit.
        int src = reversed_ ? (15 - i) : i;
        frame[2 + i] = grid[src];
    }
    digitalWrite(stbPin_, LOW);
    for (int i = 0; i < 18; ++i) {
        writeByte(frame[i]);
    }
    digitalWrite(stbPin_, HIGH);
}

std::uint8_t Tm1638Adapter::readKeys() {
    digitalWrite(stbPin_, LOW);
    delayMicroseconds(kBitDelayUs);
    writeByte(kCmdReadKeys);
    delayMicroseconds(kBitDelayUs);  // Twait before reading

    std::uint8_t keys = 0;
    for (int i = 0; i < 4; ++i) {
        // Key Sn = bit 4*((n-1)/4) of byte ((n-1)%4); shifting byte i by i
        // lands every key at bit (n-1) of the result.
        keys |= static_cast<std::uint8_t>(readByteRaw() << i);
    }
    digitalWrite(stbPin_, HIGH);
    return keys;
}

}  // namespace wc
