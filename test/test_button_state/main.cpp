// Host tests for debounced button short-press detection.
// Run: pio test -e native
#include <unity.h>

#include "ui/ButtonController.h"

void test_single_press_debounce(void) {
    wc::ButtonController btn;
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x00, 0));     // idle
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x01, 10));    // press S1, raw changed
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x01, 30));    // still < 40 ms -> no event
    TEST_ASSERT_EQUAL_UINT8(0x01, btn.poll(0x01, 60));    // >= 40 ms -> short press
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x01, 80));    // held, no repeat
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x00, 100));   // release
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x00, 150));   // release stable
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x01, 160));   // press again
    TEST_ASSERT_EQUAL_UINT8(0x01, btn.poll(0x01, 210));   // second short press
}

void test_bounce_does_not_double_fire(void) {
    wc::ButtonController btn;
    btn.poll(0x00, 0);
    // Bouncy press: raw toggles around t=10..30, then settles high.
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x01, 10));
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x00, 20));   // bounce low resets timer
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x01, 30));
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x01, 40));   // < 40 ms since t=30
    TEST_ASSERT_EQUAL_UINT8(0x01, btn.poll(0x01, 75));   // exactly one event
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x01, 200));
}

void test_multiple_keys_independent(void) {
    wc::ButtonController btn;
    btn.poll(0x00, 0);
    TEST_ASSERT_EQUAL_UINT8(0x00, btn.poll(0x14, 0));    // S3 + S5 raw
    TEST_ASSERT_EQUAL_UINT8(0x14, btn.poll(0x14, 50));   // both fire independently
}

void setUp(void) {}
void tearDown(void) {}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_single_press_debounce);
    RUN_TEST(test_bounce_does_not_double_fire);
    RUN_TEST(test_multiple_keys_independent);
    return UNITY_END();
}