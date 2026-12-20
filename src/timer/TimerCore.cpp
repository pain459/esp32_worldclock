#include "timer/TimerCore.h"

namespace wc {

namespace {
// Wrap-safe elapsed time: works across the millis() 49-day wrap.
inline uint64_t elapsedSince(uint32_t startedAt, uint32_t now) {
    return static_cast<uint32_t>(now - static_cast<uint32_t>(startedAt));
}
}  // namespace

void Stopwatch::start(uint32_t nowMs) {
    accumulated_ = 0;
    startedAt_ = nowMs;
    running_ = true;
}

void Stopwatch::toggle(uint32_t nowMs) {
    if (running_) {
        accumulated_ += elapsedSince(startedAt_, nowMs);
        running_ = false;
    } else {
        startedAt_ = nowMs;
        running_ = true;
    }
}

void Stopwatch::reset() {
    accumulated_ = 0;
    startedAt_ = 0;
    running_ = false;
}

uint64_t Stopwatch::elapsedMs(uint32_t nowMs) const {
    if (!running_) {
        return accumulated_;
    }
    return accumulated_ + elapsedSince(startedAt_, nowMs);
}

void Countdown::arm(uint64_t totalMs) {
    total_ = totalMs;
    remaining_ = totalMs;
    startedAt_ = 0;
    running_ = false;
}

void Countdown::toggle(uint32_t nowMs) {
    if (total_ == 0 || remaining_ == 0) {
        return;  // nothing armed, or already finished
    }
    if (running_) {
        const uint64_t elapsed = elapsedSince(startedAt_, nowMs);
        remaining_ = elapsed >= remaining_ ? 0 : remaining_ - elapsed;
        running_ = false;
    } else {
        startedAt_ = nowMs;
        running_ = true;
    }
}

void Countdown::reset() {
    total_ = 0;
    remaining_ = 0;
    startedAt_ = 0;
    running_ = false;
}

uint64_t Countdown::remainingMs(uint32_t nowMs) const {
    if (!running_) {
        return remaining_;
    }
    const uint64_t elapsed = elapsedSince(startedAt_, nowMs);
    return elapsed >= remaining_ ? 0 : remaining_ - elapsed;
}

}  // namespace wc