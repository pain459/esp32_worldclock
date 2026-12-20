#include "ui/ButtonController.h"

#include "AppConfig.h"

namespace wc {

std::uint8_t ButtonController::poll(std::uint8_t pressedMask, std::uint32_t nowMs) {
    std::uint8_t events = 0;
    for (std::uint8_t i = 0; i < kCount; ++i) {
        Key& k = keys_[i];
        const std::uint8_t raw = static_cast<std::uint8_t>((pressedMask >> i) & 0x01);
        if (raw != k.raw) {
            // Raw changed: restart the stability timer (bounce guard).
            k.raw = raw;
            k.changedMs = nowMs;
        } else if (raw != k.stable && (nowMs - k.changedMs) >= app::DEBOUNCE_MS) {
            // Stable for the debounce window: accept the new state.
            k.stable = raw;
            if (raw == 1) {
                events |= static_cast<std::uint8_t>(1u << i);  // debounced press
            }
        }
    }
    return events;
}

}  // namespace wc