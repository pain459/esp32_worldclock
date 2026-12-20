// Host tests for the LED composition (blinking minute timer + market binary).
// Run: pio test -e native
#include <unity.h>

#include "ui/LedPolicy.h"

void test_minute_timer_steady_fills(void) {
    // Completed blocks stay steadily lit: lit-1 LEDs.
    TEST_ASSERT_EQUAL_UINT8(0x00, wc::LedPolicy::minuteTimerSteadyBits(0));   // none yet
    TEST_ASSERT_EQUAL_UINT8(0x00, wc::LedPolicy::minuteTimerSteadyBits(14));  // none yet
    TEST_ASSERT_EQUAL_UINT8(0x01, wc::LedPolicy::minuteTimerSteadyBits(15));  // D1
    TEST_ASSERT_EQUAL_UINT8(0x03, wc::LedPolicy::minuteTimerSteadyBits(30));  // D1+D2
    TEST_ASSERT_EQUAL_UINT8(0x07, wc::LedPolicy::minuteTimerSteadyBits(45));  // D1-D3
    TEST_ASSERT_EQUAL_UINT8(0x07, wc::LedPolicy::minuteTimerSteadyBits(59));  // D1-D3
}

void test_minute_timer_leader_blinks(void) {
    // The leading (current-block) LED is the one that blinks.
    TEST_ASSERT_EQUAL_UINT8(0x01, wc::LedPolicy::minuteTimerLeaderBit(0));   // D1
    TEST_ASSERT_EQUAL_UINT8(0x02, wc::LedPolicy::minuteTimerLeaderBit(20));  // D2
    TEST_ASSERT_EQUAL_UINT8(0x04, wc::LedPolicy::minuteTimerLeaderBit(35));  // D3
    TEST_ASSERT_EQUAL_UINT8(0x08, wc::LedPolicy::minuteTimerLeaderBit(50));  // D4
}

void test_market_binary_8421(void) {
    TEST_ASSERT_EQUAL_UINT8(0x80, wc::LedPolicy::marketBits(1));  // 0001 -> D8
    TEST_ASSERT_EQUAL_UINT8(0x40, wc::LedPolicy::marketBits(2));  // 0010 -> D7
    TEST_ASSERT_EQUAL_UINT8(0xC0, wc::LedPolicy::marketBits(3));  // 0011 -> D7+D8
    TEST_ASSERT_EQUAL_UINT8(0x20, wc::LedPolicy::marketBits(4));  // 0100 -> D6
    TEST_ASSERT_EQUAL_UINT8(0xA0, wc::LedPolicy::marketBits(5));  // 0101 -> D6+D8
    TEST_ASSERT_EQUAL_UINT8(0x60, wc::LedPolicy::marketBits(6));  // 0110 -> D6+D7
    TEST_ASSERT_EQUAL_UINT8(0xE0, wc::LedPolicy::marketBits(7));  // 0111 -> D6+D7+D8
    TEST_ASSERT_EQUAL_UINT8(0x10, wc::LedPolicy::marketBits(8));  // 1000 -> D5
}

void test_compute_blink_toggles_leader(void) {
    // sec 20 -> D1 steady + D2 leader; market 3 -> D7+D8.
    TEST_ASSERT_EQUAL_UINT8(0x01 | 0x02 | 0xC0, wc::LedPolicy::compute(20, 3, true));
    TEST_ASSERT_EQUAL_UINT8(0x01 | 0x00 | 0xC0, wc::LedPolicy::compute(20, 3, false));
    // sec 50 -> D1-D3 steady + D4 leader; market 8 -> D5.
    TEST_ASSERT_EQUAL_UINT8(0x07 | 0x08 | 0x10, wc::LedPolicy::compute(50, 8, true));
    TEST_ASSERT_EQUAL_UINT8(0x07 | 0x00 | 0x10, wc::LedPolicy::compute(50, 8, false));
    // blinkOn must be the ONLY difference (the leader toggles).
    TEST_ASSERT_EQUAL_UINT8(0x02, wc::LedPolicy::compute(20, 0, true) ^ wc::LedPolicy::compute(20, 0, false));
}

void setUp(void) {}
void tearDown(void) {}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_minute_timer_steady_fills);
    RUN_TEST(test_minute_timer_leader_blinks);
    RUN_TEST(test_market_binary_8421);
    RUN_TEST(test_compute_blink_toggles_leader);
    return UNITY_END();
}