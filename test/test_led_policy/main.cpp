// Host tests for the LED composition (minute timer + market binary selector).
// Run: pio test -e native
#include <unity.h>

#include "ui/LedPolicy.h"

void test_minute_timer_fills_then_resets(void) {
    // D1..D4 = bits 0..3. One LED per 15 s block.
    TEST_ASSERT_EQUAL_UINT8(0x01, wc::LedPolicy::minuteTimerBits(0));   // D1
    TEST_ASSERT_EQUAL_UINT8(0x01, wc::LedPolicy::minuteTimerBits(14));  // D1
    TEST_ASSERT_EQUAL_UINT8(0x03, wc::LedPolicy::minuteTimerBits(15));  // D1+D2
    TEST_ASSERT_EQUAL_UINT8(0x03, wc::LedPolicy::minuteTimerBits(29));  // D1+D2
    TEST_ASSERT_EQUAL_UINT8(0x07, wc::LedPolicy::minuteTimerBits(30));  // D1-D3
    TEST_ASSERT_EQUAL_UINT8(0x0F, wc::LedPolicy::minuteTimerBits(45));  // D1-D4
    TEST_ASSERT_EQUAL_UINT8(0x0F, wc::LedPolicy::minuteTimerBits(59));  // D1-D4
}

void test_market_binary_8421(void) {
    // Weights D5=8 D6=4 D7=2 D8=1 -> bits 4,5,6,7.
    TEST_ASSERT_EQUAL_UINT8(0x80, wc::LedPolicy::marketBits(1));  // 0001 -> D8
    TEST_ASSERT_EQUAL_UINT8(0x40, wc::LedPolicy::marketBits(2));  // 0010 -> D7
    TEST_ASSERT_EQUAL_UINT8(0xC0, wc::LedPolicy::marketBits(3));  // 0011 -> D7+D8
    TEST_ASSERT_EQUAL_UINT8(0x20, wc::LedPolicy::marketBits(4));  // 0100 -> D6
    TEST_ASSERT_EQUAL_UINT8(0xA0, wc::LedPolicy::marketBits(5));  // 0101 -> D6+D8
    TEST_ASSERT_EQUAL_UINT8(0x60, wc::LedPolicy::marketBits(6));  // 0110 -> D6+D7
    TEST_ASSERT_EQUAL_UINT8(0xE0, wc::LedPolicy::marketBits(7));  // 0111 -> D6+D7+D8
    TEST_ASSERT_EQUAL_UINT8(0x10, wc::LedPolicy::marketBits(8));  // 1000 -> D5
}

void test_compute_ors_groups(void) {
    // Minute and market nibbles must not overlap (bits 0-3 vs 4-7).
    TEST_ASSERT_EQUAL_UINT8(0x03 | 0xC0, wc::LedPolicy::compute(20, 3));  // D1+D2, D7+D8
    TEST_ASSERT_EQUAL_UINT8(0x0F | 0x10, wc::LedPolicy::compute(50, 8));  // D1-D4, D5
    TEST_ASSERT_EQUAL_UINT8(0x01 | 0x00, wc::LedPolicy::compute(5, 0));   // market 0 -> no market bits
}

void setUp(void) {}
void tearDown(void) {}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_minute_timer_fills_then_resets);
    RUN_TEST(test_market_binary_8421);
    RUN_TEST(test_compute_ors_groups);
    return UNITY_END();
}