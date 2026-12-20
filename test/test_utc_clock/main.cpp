// Host-side tests for UtcClock sync-state logic and the backoff schedule.
// Run: pio test -e native
#include <unity.h>

#include "RetryPolicy.h"
#include "time/UtcClock.h"

using wc::SyncState;
using wc::UtcClock;

static constexpr std::int64_t kNow = 1767225600;  // 2026-01-01 00:00:00 UTC

void test_never_synced(void) {
    UtcClock c;
    TEST_ASSERT_EQUAL_INT(-1, c.syncAgeSec(kNow));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SyncState::kNeverSynced),
                          static_cast<int>(c.state(kNow)));
    TEST_ASSERT_TRUE(c.syncDue(kNow));
}

void test_fresh_sync(void) {
    UtcClock c;
    c.markSynced(kNow - 3600);  // synced 1 h ago
    TEST_ASSERT_EQUAL_INT(3600, c.syncAgeSec(kNow));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SyncState::kFresh),
                          static_cast<int>(c.state(kNow)));
    TEST_ASSERT_FALSE(c.syncDue(kNow));
}

void test_stale_transition_at_24h(void) {
    UtcClock c;
    // Boundary: exactly 24 h is still fresh (plan §4.4: "<= 24 h" solid)
    c.markSynced(kNow - 86400);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SyncState::kFresh),
                          static_cast<int>(c.state(kNow)));
    // One second past 24 h -> stale
    c.markSynced(kNow - 86401);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SyncState::kStale),
                          static_cast<int>(c.state(kNow)));
}

void test_resync_due_at_6h(void) {
    UtcClock c;
    c.markSynced(kNow - app::NTP_RESYNC_INTERVAL_S + 1);  // just under 6 h
    TEST_ASSERT_FALSE(c.syncDue(kNow));
    c.markSynced(kNow - app::NTP_RESYNC_INTERVAL_S);  // exactly 6 h
    TEST_ASSERT_TRUE(c.syncDue(kNow));
}

void test_negative_age_clamps_to_zero(void) {
    UtcClock c;
    c.markSynced(kNow + 100);  // "future" sync (clock stepped back)
    TEST_ASSERT_EQUAL_INT(0, c.syncAgeSec(kNow));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SyncState::kFresh),
                          static_cast<int>(c.state(kNow)));
}

void test_clear_sync(void) {
    UtcClock c;
    c.markSynced(kNow - 60);
    c.clearSync();
    TEST_ASSERT_EQUAL_INT(0, c.lastSyncUtc());
    TEST_ASSERT_EQUAL_INT(-1, c.syncAgeSec(kNow));
    TEST_ASSERT_EQUAL_INT(static_cast<int>(SyncState::kNeverSynced),
                          static_cast<int>(c.state(kNow)));
}

void test_backoff_schedule(void) {
    TEST_ASSERT_EQUAL_UINT32(60, wc::backoffDelaySec(0));
    TEST_ASSERT_EQUAL_UINT32(300, wc::backoffDelaySec(1));
    TEST_ASSERT_EQUAL_UINT32(900, wc::backoffDelaySec(2));
    TEST_ASSERT_EQUAL_UINT32(3600, wc::backoffDelaySec(3));
    TEST_ASSERT_EQUAL_UINT32(3600, wc::backoffDelaySec(9));
}

void setUp(void) {}
void tearDown(void) {}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_never_synced);
    RUN_TEST(test_fresh_sync);
    RUN_TEST(test_stale_transition_at_24h);
    RUN_TEST(test_resync_due_at_6h);
    RUN_TEST(test_negative_age_clamps_to_zero);
    RUN_TEST(test_clear_sync);
    RUN_TEST(test_backoff_schedule);
    return UNITY_END();
}
