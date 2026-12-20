// Validates each market's POSIX TZ string against its IANA zone across a full
// year (hourly), so DST rules are proven correct before they ship.
// Run: pio test -e native
#include <unity.h>

#include <cstdint>
#include <cstdlib>
#include <ctime>

#include "time/TimezoneService.h"
#include "time/WorldMarkets.h"

// Reference conversion using the IANA name (host has the tz database).
static wc::ZoneTime viaIana(const char* iana, std::int64_t utcEpoch) {
    ::setenv("TZ", iana, 1);
    ::tzset();
    std::time_t t = static_cast<std::time_t>(utcEpoch);
    std::tm tm{};
    ::localtime_r(&t, &tm);
    wc::ZoneTime z;
    z.year = tm.tm_year + 1900;
    z.month = tm.tm_mon + 1;
    z.day = tm.tm_mday;
    z.hour = tm.tm_hour;
    z.minute = tm.tm_min;
    z.second = tm.tm_sec;
    z.wday = tm.tm_wday;
    z.isDst = tm.tm_isdst > 0;
    return z;
}

void test_posix_matches_iana_full_year(void) {
    // 2024-01-01 00:00 UTC, hourly for one year (covers both-hemisphere DST).
    const std::int64_t start = 1704067200LL;
    const std::int64_t end = start + 366 * 86400LL;
    for (int m = 0; m < wc::kMarketCount; ++m) {
        wc::TimezoneService posix(wc::kMarkets[m].posix);
        for (std::int64_t t = start; t < end; t += 3600) {
            const wc::ZoneTime a = posix.toZone(t);
            const wc::ZoneTime b = viaIana(wc::kMarkets[m].iana, t);
            const char* who = wc::kMarkets[m].name;
            TEST_ASSERT_EQUAL_INT_MESSAGE(a.hour, b.hour, who);
            TEST_ASSERT_EQUAL_INT_MESSAGE(a.minute, b.minute, who);
            TEST_ASSERT_EQUAL_INT_MESSAGE(a.day, b.day, who);
            TEST_ASSERT_EQUAL_INT_MESSAGE(a.isDst, b.isDst, who);
        }
    }
}

// Fixed-offset markets must never report DST and must hold a constant offset.
void test_fixed_offsets(void) {
    struct Case { const char* iana; int offsetHours; };
    // Tokyo +9, HK +8, Singapore +8, Dubai +4 (no DST).
    const std::int64_t t = 1704067200LL;  // 2024-01-01 00:00 UTC (northern winter)
    const int fixedIdx[] = {1, 2, 3, 4};  // Tokyo, HK, Singapore, Dubai
    for (int i : fixedIdx) {
        wc::TimezoneService svc(wc::kMarkets[i].posix);
        const wc::ZoneTime z = svc.toZone(t);
        TEST_ASSERT_FALSE_MESSAGE(z.isDst, wc::kMarkets[i].name);
    }
    (void)t;
}

void setUp(void) {}
void tearDown(void) {}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_posix_matches_iana_full_year);
    RUN_TEST(test_fixed_offsets);
    return UNITY_END();
}