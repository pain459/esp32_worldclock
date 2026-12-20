#pragma once

#include <cstdint>

namespace wc {

// Debounced short-press detection for the 8 TM1638 keys (S1..S8).
//
// Pure: the caller supplies the raw pressed-state bitmask and a monotonic
// millisecond clock, so it is host-testable (env:native) with no hardware.
// Emits exactly one short press per physical press, on the debounced rising
// edge (no auto-repeat while held, no spurious edges from bounce).
class ButtonController {
public:
    // pressedMask: bit i = key S(i+1) currently pressed (raw, pre-debounce).
    // nowMs:       monotonic milliseconds (e.g. millis()).
    // Returns a bitmask of keys that produced a short press on this tick.
    std::uint8_t poll(std::uint8_t pressedMask, std::uint32_t nowMs);

private:
    static constexpr std::uint8_t kCount = 8;

    struct Key {
        std::uint8_t raw = 0;        // last raw sample
        std::uint8_t stable = 0;     // debounced state
        std::uint32_t changedMs = 0; // when raw last changed
    };

    Key keys_[kCount];
};

}  // namespace wc