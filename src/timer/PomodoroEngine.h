#pragma once

#include <cstdint>

namespace wc {

// Pure Pomodoro phase state machine (host-testable). Phases alternate
// work -> break -> work ... until stopped; phase transitions carry over
// leftover time so a long stall never desyncs the cycle. Presets are
// (work minutes, break minutes); the caller injects `nowMs` (millis()).
class PomodoroEngine {
public:
    enum class Phase { kIdle, kWork, kBreak };

    struct Preset {
        uint32_t workMin;
        uint32_t breakMin;
    };
    static constexpr int kPresetCount = 3;
    static const Preset kPresets[kPresetCount];  // 25/5, 50/10, 90/20

    void selectPreset(int index);   // clamp 0..kPresetCount-1 (idle only)
    void start(uint32_t nowMs);     // idle -> work, running
    void togglePause(uint32_t nowMs);
    void stop();                    // -> idle, zero rounds
    void poll(uint32_t nowMs);      // advance phase transitions while running

    Phase phase() const { return phase_; }
    bool running() const { return running_; }
    uint32_t completedRounds() const { return rounds_; }
    uint64_t phaseTotalMs() const;            // duration of the current phase
    uint64_t phaseRemainingMs(uint32_t nowMs) const;

private:
    uint64_t phaseDurationMs(Phase p) const;
    uint64_t advanceFrom(uint32_t nowMs) const;  // ms elapsed in current phase

    int preset_ = 0;
    Phase phase_ = Phase::kIdle;
    bool running_ = false;
    uint32_t phaseStarted_ = 0;        // millis() of current phase start
    uint64_t pausedRemaining_ = 0;     // ms left in current phase when paused
    uint32_t rounds_ = 0;              // completed work sessions
};

}  // namespace wc