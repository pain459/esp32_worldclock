#include "timer/PomodoroEngine.h"

namespace wc {

const PomodoroEngine::Preset PomodoroEngine::kPresets[kPresetCount] = {
    {25, 5},
    {50, 10},
    {90, 20},
};

namespace {
inline uint64_t elapsedSince(uint32_t startedAt, uint32_t now) {
    return static_cast<uint32_t>(now - static_cast<uint32_t>(startedAt));
}
}  // namespace

void PomodoroEngine::selectPreset(int index) {
    if (index < 0) {
        index = 0;
    }
    if (index >= kPresetCount) {
        index = kPresetCount - 1;
    }
    preset_ = index;
}

void PomodoroEngine::start(uint32_t nowMs) {
    phase_ = Phase::kWork;
    running_ = true;
    phaseStarted_ = nowMs;
    pausedRemaining_ = phaseDurationMs(Phase::kWork);
    rounds_ = 0;
}

void PomodoroEngine::togglePause(uint32_t nowMs) {
    if (phase_ == Phase::kIdle) {
        return;
    }
    if (running_) {
        pausedRemaining_ = phaseRemainingMs(nowMs);
        running_ = false;
    } else {
        // Resume so the phase keeps its paused remaining time: rewind
        // phaseStarted_ by the ms already consumed in this phase.
        const uint64_t dur = phaseDurationMs(phase_);
        const uint64_t consumed = dur - pausedRemaining_;
        phaseStarted_ = static_cast<uint32_t>(nowMs - static_cast<uint32_t>(consumed));
        running_ = true;
    }
}

void PomodoroEngine::stop() {
    phase_ = Phase::kIdle;
    running_ = false;
    phaseStarted_ = 0;
    pausedRemaining_ = 0;
    rounds_ = 0;
}

void PomodoroEngine::poll(uint32_t nowMs) {
    if (!running_) {
        return;
    }
    // Carry leftover time across boundaries so long stalls stay in sync.
    while (running_) {
        const uint64_t dur = phaseDurationMs(phase_);
        const uint64_t elapsed = elapsedSince(phaseStarted_, nowMs);
        if (elapsed < dur) {
            break;
        }
        phaseStarted_ += static_cast<uint32_t>(dur);
        if (phase_ == Phase::kWork) {
            ++rounds_;
            phase_ = Phase::kBreak;
        } else {
            phase_ = Phase::kWork;
        }
        pausedRemaining_ = phaseDurationMs(phase_) - static_cast<uint32_t>(elapsed - dur);
    }
}

uint64_t PomodoroEngine::phaseDurationMs(Phase p) const {
    const uint32_t min = (p == Phase::kBreak) ? kPresets[preset_].breakMin
                                              : kPresets[preset_].workMin;
    return static_cast<uint64_t>(min) * 60000;
}

uint64_t PomodoroEngine::phaseTotalMs() const {
    return phaseDurationMs(phase_);
}

uint64_t PomodoroEngine::phaseRemainingMs(uint32_t nowMs) const {
    if (phase_ == Phase::kIdle) {
        return phaseDurationMs(Phase::kWork);  // armed: show the work preset
    }
    if (!running_) {
        return pausedRemaining_;
    }
    const uint64_t dur = phaseDurationMs(phase_);
    const uint64_t elapsed = elapsedSince(phaseStarted_, nowMs);
    return elapsed >= dur ? 0 : dur - elapsed;
}

}  // namespace wc