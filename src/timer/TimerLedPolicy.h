#pragma once

#include <cstdint>

#include "timer/PomodoroEngine.h"

namespace wc {

// LED bitmaps for the module-2 timer modes (pure, host-testable).
// Bits map to LEDs D1..D8 via DisplayRenderer::applyLedBitmap (bit i = D(i+1)).
class TimerLedPolicy {
public:
    // Countdown: progress bar. Fills D1..D8 proportionally to elapsed time.
    static std::uint8_t countdownProgress(std::uint64_t elapsedMs,
                                          std::uint64_t totalMs);

    // Pomodoro: work progress fills D1-D4, break progress fills D5-D8.
    static std::uint8_t pomodoroProgress(PomodoroEngine::Phase phase,
                                         std::uint64_t phaseElapsedMs,
                                         std::uint64_t phaseTotalMs);
};

}  // namespace wc