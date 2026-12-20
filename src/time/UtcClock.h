#pragma once

#include <cstdint>

#include "AppConfig.h"

namespace wc {

// SNTP sync state for the D8 LED and UI (plan §4.4, §5.1):
// never synced -> no time shown; fresh (age <= 24 h) -> solid;
// stale (age > 24 h but synced) -> slow blink.
enum class SyncState {
    kNeverSynced,
    kFresh,
    kStale,
};

// Tracks UTC sync metadata. The epoch itself lives in the system clock
// (set via settimeofday by the SNTP code); this class only records when
// the last successful sync happened and derives age/state.
// Pure POSIX logic: host-testable, no Arduino dependency.
class UtcClock {
public:
    void markSynced(std::int64_t syncedAtUtc);
    void clearSync();  // treat as never synced (e.g. invalidation)

    std::int64_t lastSyncUtc() const { return lastSyncUtc_; }

    static std::int64_t nowUtc();

    // Age in seconds; returns -1 when never synced. Negative ages
    // (clock stepped backwards) clamp to 0.
    std::int64_t syncAgeSec(std::int64_t now) const;

    SyncState state(std::int64_t now) const;

    // True when a (re)sync should be attempted: never synced, or the
    // last sync is older than app::NTP_RESYNC_INTERVAL_S.
    bool syncDue(std::int64_t now) const;

private:
    std::int64_t lastSyncUtc_ = 0;  // 0 = never synced
};

}  // namespace wc
