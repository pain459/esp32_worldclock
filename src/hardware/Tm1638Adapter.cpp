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
    // Caller must hold DIO in INPUT (bus released) for the entire read so the
    // ESP32 never fights the TM1638's output. Sample after CLK falls.
    std::uint8_t b = 0;
    for (int i = 0; i < 8; ++i) {
        digitalWrite(clkPin_, LOW);
        if (digitalRead(dioPin_) == HIGH) {
            b |= static_cast<std::uint8_t>(1 << i);
        }
        delayMicroseconds(kBitDelayUs);
        digitalWrite(clkPin_, HIGH);
        delayMicroseconds(kBitDelayUs);
    }
    return b;
}

void Tm1638Adapter::clear() {
    // Transaction 1: data-write mode set (auto address increment, base addr 0).
    // Must be its own STB transaction: if 0xC0 followed 0x40 inside one burst,
    // the chip would consume 0xC0 as data and shift the whole frame by one byte.
    digitalWrite(stbPin_, LOW);
    writeByte(kCmdDataAutoInc);
    digitalWrite(stbPin_, HIGH);

    // Transaction 2: set address 0x00, then 16 display-RAM bytes (auto-increment).
    std::uint8_t frame[1 + 16];
    frame[0] = kCmdAddrBase;  // address 0x00
    std::fill(frame + 1, frame + 17, 0);
    digitalWrite(stbPin_, LOW);
    for (int i = 0; i < 17; ++i) {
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
    // Transaction 1: data-write mode set (auto address increment, base addr 0).
    // Kept in its own STB transaction so the 0xC0 below is parsed as the
    // set-address command, not as data (which would shift the frame by one).
    digitalWrite(stbPin_, LOW);
    writeByte(kCmdDataAutoInc);
    digitalWrite(stbPin_, HIGH);

    // Transaction 2: set address 0x00 + all 16 bytes in one burst so digits
    // update atomically (anti-ghosting). Digit bytes live at even grid indices,
    // LED bytes at odd ones. Reversal flips order for modules whose address 0
    // is the rightmost digit.
    std::uint8_t frame[1 + 16];
    frame[0] = kCmdAddrBase;  // address 0x00
    for (int i = 0; i < 16; ++i) {
        int src = reversed_ ? (15 - i) : i;
        frame[1 + i] = grid[src];
    }
    digitalWrite(stbPin_, LOW);
    for (int i = 0; i < 17; ++i) {
        writeByte(frame[i]);
    }
    digitalWrite(stbPin_, HIGH);
}

std::uint8_t Tm1638Adapter::readKeys() {
    // Set address 0x00 first (matches the reference driver; keeps the pointer
    // consistent even though the key scan itself is address-independent).
    digitalWrite(stbPin_, LOW);
    writeByte(kCmdAddrBase);
    digitalWrite(stbPin_, HIGH);

    digitalWrite(stbPin_, LOW);
    delayMicroseconds(kBitDelayUs);
    writeByte(kCmdReadKeys);
    delayMicroseconds(kBitDelayUs * 3);  // Twait before the chip drives DIO

    // Hold DIO released (input) across all 4 bytes; bit (n-1) of the result
    // is key Sn (byte i shifted left by i lands S(i*4+1..4) at bits i*4..).
    pinMode(dioPin_, INPUT);
    std::uint8_t keys = 0;
    for (int i = 0; i < 4; ++i) {
        keys |= static_cast<std::uint8_t>(readByteRaw() << i);
    }
    pinMode(dioPin_, OUTPUT);
    digitalWrite(dioPin_, LOW);
    digitalWrite(stbPin_, HIGH);
    return keys;
}

}  // namespace wc
