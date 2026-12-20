#include "time/UtcClock.h"

#include <ctime>

namespace wc {

void UtcClock::markSynced(std::int64_t syncedAtUtc) {
    lastSyncUtc_ = syncedAtUtc;
}

void UtcClock::clearSync() {
    lastSyncUtc_ = 0;
}

std::int64_t UtcClock::nowUtc() {
    return static_cast<std::int64_t>(::time(nullptr));
}

std::int64_t UtcClock::syncAgeSec(std::int64_t now) const {
    if (lastSyncUtc_ == 0) {
        return -1;
    }
    const std::int64_t age = now - lastSyncUtc_;
    return age < 0 ? 0 : age;
}

SyncState UtcClock::state(std::int64_t now) const {
    if (lastSyncUtc_ == 0) {
        return SyncState::kNeverSynced;
    }
    return syncAgeSec(now) <= static_cast<std::int64_t>(app::SYNC_STALE_AGE_S)
               ? SyncState::kFresh
               : SyncState::kStale;
}

bool UtcClock::syncDue(std::int64_t now) const {
    if (lastSyncUtc_ == 0) {
        return true;
    }
    return syncAgeSec(now) >= static_cast<std::int64_t>(app::NTP_RESYNC_INTERVAL_S);
}

}  // namespace wc
