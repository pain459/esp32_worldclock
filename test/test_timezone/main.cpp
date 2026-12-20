// Host-side timezone engine tests (CLK-003, partial CLK-203/204).
// Run: pio test -e native
#include <unity.h>

#include <cstdint>
#include <cstdlib>
#include <ctime>

#include "time/TimezoneService.h"

using wc::TimezoneService;
using wc::ZoneTime;

// Build a UTC epoch from a UTC calendar time (TZ forced to UTC).
static std::int64_t utcEpoch(int year, int month, int day, int hour, int minute, int second) {
    std::tm t{};
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_min = minute;
    t.tm_sec = second;
    t.tm_isdst = 0;
    ::setenv("TZ", "UTC0", 1);
    ::tzset();
    return static_cast<std::int64_t>(::mktime(&t));
}

static const TimezoneService kIst(TimezoneService::istPosixTz());
static const TimezoneService kEt(TimezoneService::etPosixTz());

void test_ist_fixed_offset(void) {
    // 2026-06-15 12:00 UTC -> IST 17:30 (UTC+05:30, never DST)
    const ZoneTime z = kIst.toZone(utcEpoch(2026, 6, 15, 12, 0, 0));
    TEST_ASSERT_EQUAL_INT(2026, z.year);
    TEST_ASSERT_EQUAL_INT(6, z.month);
    TEST_ASSERT_EQUAL_INT(15, z.day);
    TEST_ASSERT_EQUAL_INT(17, z.hour);
    TEST_ASSERT_EQUAL_INT(30, z.minute);
    TEST_ASSERT_FALSE(z.isDst);
}

void test_ist_date_boundary(void) {
    // 2026-06-15 23:59 UTC -> IST 2026-06-16 05:29 (date rolls over)
    const ZoneTime z = kIst.toZone(utcEpoch(2026, 6, 15, 23, 59, 0));
    TEST_ASSERT_EQUAL_INT(16, z.day);
    TEST_ASSERT_EQUAL_INT(5, z.hour);
    TEST_ASSERT_EQUAL_INT(29, z.minute);
}

void test_et_winter_est(void) {
    // 2026-01-15 12:00 UTC -> EST 07:00 (UTC-05:00)
    const ZoneTime z = kEt.toZone(utcEpoch(2026, 1, 15, 12, 0, 0));
    TEST_ASSERT_EQUAL_INT(15, z.day);
    TEST_ASSERT_EQUAL_INT(7, z.hour);
    TEST_ASSERT_FALSE(z.isDst);
}

void test_et_summer_edt(void) {
    // 2026-07-15 12:00 UTC -> EDT 08:00 (UTC-04:00)
    const ZoneTime z = kEt.toZone(utcEpoch(2026, 7, 15, 12, 0, 0));
    TEST_ASSERT_EQUAL_INT(15, z.day);
    TEST_ASSERT_EQUAL_INT(8, z.hour);
    TEST_ASSERT_TRUE(z.isDst);
}

void test_et_spring_forward(void) {
    // US DST 2026 starts 2026-03-08 02:00 local (07:00 UTC):
    // local 02:xx does not exist; 07:00 UTC -> 03:00 EDT.
    const ZoneTime z = kEt.toZone(utcEpoch(2026, 3, 8, 7, 0, 0));
    TEST_ASSERT_EQUAL_INT(8, z.day);
    TEST_ASSERT_EQUAL_INT(3, z.hour);
    TEST_ASSERT_TRUE(z.isDst);
    // One minute earlier: 06:59 UTC -> 01:59 EST
    const ZoneTime before = kEt.toZone(utcEpoch(2026, 3, 8, 6, 59, 0));
    TEST_ASSERT_EQUAL_INT(1, before.hour);
    TEST_ASSERT_FALSE(before.isDst);
}

void test_et_fall_back(void) {
    // US DST 2026 ends 2026-11-01 02:00 EDT (06:00 UTC); clocks return to 01:00 EST.
    // First pass: 05:00 UTC -> 01:00 EDT (DST still active)
    const ZoneTime first = kEt.toZone(utcEpoch(2026, 11, 1, 5, 0, 0));
    TEST_ASSERT_EQUAL_INT(1, first.hour);
    TEST_ASSERT_TRUE(first.isDst);
    // Second pass: 06:30 UTC -> 01:30 EST (standard time)
    const ZoneTime second = kEt.toZone(utcEpoch(2026, 11, 1, 6, 30, 0));
    TEST_ASSERT_EQUAL_INT(1, second.hour);
    TEST_ASSERT_EQUAL_INT(30, second.minute);
    TEST_ASSERT_FALSE(second.isDst);
}

void test_year_boundary(void) {
    // 2026-12-31 23:30 UTC -> IST 2027-01-01 05:00
    const ZoneTime z = kIst.toZone(utcEpoch(2026, 12, 31, 23, 30, 0));
    TEST_ASSERT_EQUAL_INT(2027, z.year);
    TEST_ASSERT_EQUAL_INT(1, z.month);
    TEST_ASSERT_EQUAL_INT(1, z.day);
    TEST_ASSERT_EQUAL_INT(5, z.hour);
}

void setUp(void) {}
void tearDown(void) {}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_ist_fixed_offset);
    RUN_TEST(test_ist_date_boundary);
    RUN_TEST(test_et_winter_est);
    RUN_TEST(test_et_summer_edt);
    RUN_TEST(test_et_spring_forward);
    RUN_TEST(test_et_fall_back);
    RUN_TEST(test_year_boundary);
    return UNITY_END();
}
