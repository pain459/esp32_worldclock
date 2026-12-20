#pragma once

#include <cstdint>

namespace wc {

// 3-wire TM1638 driver (STB/CLK/DIO bit-bang, LSB-first). Target-only.
//
// Protocol facts verified against the Titan Micro TM1638 datasheet (V1.3)
// and two independent open-source implementations:
//   0x40        data write, address auto-increment
//   0x42        key scan read (4 bytes follow)
//   0xC0|addr   set display address (0x00-0x0F)
//   0x80        display off; 0x88|level  display on + brightness (0-7)
// Display RAM: even addresses = digit segment bytes (0x00 = leftmost digit
// with the default orientation), odd addresses = LED bytes (bit0).
// Keys: key Sn = bit 4*((n-1)/4) of byte ((n-1)%4); readKeys() packs this
// so that bit (n-1) = key Sn.
class Tm1638Adapter {
public:
    void begin(int stbPin, int clkPin, int dioPin);

    void clear();  // zero all 16 display RAM bytes + display on
    void setBrightness(std::uint8_t level);  // 0-7
    void displayOff();

    // Single-burst frame write (plan §5.2): one STB transaction sends
    // [0x40][0xC0][grid[0..15]] so digits update atomically (anti-ghosting).
    void writeFrame(const std::uint8_t grid[16]);

    // Bit (n-1) set = key Sn pressed (S1 = LSB).
    std::uint8_t readKeys();

    // Set true if the physical module renders digits/LEDs in reverse
    // order (verify during CLK-103/104 bring-up).
    void setReversed(bool reversed) { reversed_ = reversed; }

private:
    void writeByte(std::uint8_t b);
    std::uint8_t readByteRaw();

    int stbPin_ = -1;
    int clkPin_ = -1;
    int dioPin_ = -1;
    bool reversed_ = false;
};

}  // namespace wc
