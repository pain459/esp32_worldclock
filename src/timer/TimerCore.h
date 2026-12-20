#pragma once

#include <cstdint>

namespace wc {

// Pure stopwatch state machine (host-testable). Time base is millis();
// the caller injects `nowMs` so tests are deterministic.
class Stopwatch {
public:
    void start(uint32_t nowMs);   // reset + run from zero
    void toggle(uint32_t nowMs);  // pause if running, resume/start otherwise
    void reset();                 // stop + zero
    bool running() const { return running_; }
    uint64_t elapsedMs(uint32_t nowMs) const;

private:
    uint64_t accumulated_ = 0;  // ms banked while paused
    uint64_t startedAt_ = 0;    // millis() of last start (valid when running_)
    bool running_ = false;
};

// Pure countdown state machine. Arms with a total duration, counts down,
// clamps at zero. Caller detects completion via remainingMs()==0.
class Countdown {
public:
    void arm(uint64_t totalMs);            // set target, stopped at full
    void toggle(uint32_t nowMs);           // start / pause / resume (no-op at zero)
    void reset();                          // re-arm at full, stopped
    bool running() const { return running_; }
    uint64_t totalMs() const { return total_; }
    uint64_t remainingMs(uint32_t nowMs) const;

private:
    uint64_t total_ = 0;
    uint64_t remaining_ = 0;  // ms left when stopped/paused
    uint64_t startedAt_ = 0;
    bool running_ = false;
};

}  // namespace wc