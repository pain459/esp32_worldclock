// Host tests for the module-2 timer LED policies.
// Run: pio test -e native
#include <unity.h>

#include <cstdint>

#include "timer/PomodoroEngine.h"
#include "timer/TimerLedPolicy.h"

void test_countdown_progress_fill(void) {
    // Rounded progress bar across D1..D8.
    TEST_ASSERT_EQUAL_UINT8(0x00, wc::TimerLedPolicy::countdownProgress(0, 60000));
    TEST_ASSERT_EQUAL_UINT8(0x01, wc::TimerLedPolicy::countdownProgress(7500, 60000));   // 1/8
    TEST_ASSERT_EQUAL_UINT8(0x07, wc::TimerLedPolicy::countdownProgress(22500, 60000));  // 3/8
    TEST_ASSERT_EQUAL_UINT8(0xFF, wc::TimerLedPolicy::countdownProgress(60000, 60000));  // done
    TEST_ASSERT_EQUAL_UINT8(0xFF, wc::TimerLedPolicy::countdownProgress(90000, 60000));  // clamped
    TEST_ASSERT_EQUAL_UINT8(0x00, wc::TimerLedPolicy::countdownProgress(0, 0));          // no total
}

void test_pomodoro_work_uses_d1_d4(void) {
    TEST_ASSERT_EQUAL_UINT8(0x00, wc::TimerLedPolicy::pomodoroProgress(
        wc::PomodoroEngine::Phase::kWork, 0, 1000));
    TEST_ASSERT_EQUAL_UINT8(0x01, wc::TimerLedPolicy::pomodoroProgress(
        wc::PomodoroEngine::Phase::kWork, 250, 1000));
    TEST_ASSERT_EQUAL_UINT8(0x0F, wc::TimerLedPolicy::pomodoroProgress(
        wc::PomodoroEngine::Phase::kWork, 1000, 1000));
}

void test_pomodoro_break_uses_d5_d8(void) {
    TEST_ASSERT_EQUAL_UINT8(0x00, wc::TimerLedPolicy::pomodoroProgress(
        wc::PomodoroEngine::Phase::kBreak, 0, 1000));
    TEST_ASSERT_EQUAL_UINT8(0x10, wc::TimerLedPolicy::pomodoroProgress(
        wc::PomodoroEngine::Phase::kBreak, 250, 1000));
    TEST_ASSERT_EQUAL_UINT8(0xF0, wc::TimerLedPolicy::pomodoroProgress(
        wc::PomodoroEngine::Phase::kBreak, 1000, 1000));
}

void setUp(void) {}
void tearDown(void) {}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_countdown_progress_fill);
    RUN_TEST(test_pomodoro_work_uses_d1_d4);
    RUN_TEST(test_pomodoro_break_uses_d5_d8);
    return UNITY_END();
}