#include "timer/TimerLedPolicy.h"

namespace wc {

namespace {
// Round elapsed/total into `slots` filled LEDs (0..slots) and build the
// fill bitmap starting at bit `base`.
std::uint8_t fillBitmap(std::uint64_t elapsedMs, std::uint64_t totalMs,
                        int slots, int base) {
    if (totalMs == 0) {
        return 0;
    }
    std::uint64_t lit = (elapsedMs * static_cast<std::uint64_t>(slots)
                         + totalMs / 2) / totalMs;  // rounded
    if (lit > static_cast<std::uint64_t>(slots)) {
        lit = static_cast<std::uint64_t>(slots);
    }
    return static_cast<std::uint8_t>(((1u << lit) - 1u) << base);
}
}  // namespace

std::uint8_t TimerLedPolicy::countdownProgress(std::uint64_t elapsedMs,
                                               std::uint64_t totalMs) {
    return fillBitmap(elapsedMs, totalMs, 8, 0);  // D1..D8
}

std::uint8_t TimerLedPolicy::pomodoroProgress(PomodoroEngine::Phase phase,
                                              std::uint64_t phaseElapsedMs,
                                              std::uint64_t phaseTotalMs) {
    if (phase == PomodoroEngine::Phase::kBreak) {
        return fillBitmap(phaseElapsedMs, phaseTotalMs, 4, 4);  // D5..D8
    }
    return fillBitmap(phaseElapsedMs, phaseTotalMs, 4, 0);  // work / idle: D1..D4
}

}  // namespace wc