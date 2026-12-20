// Host tests for the module-2 timer state machines.
// Run: pio test -e native
#include <unity.h>

#include <cstdint>

#include "timer/PomodoroEngine.h"
#include "timer/TimerCore.h"

using wc::Countdown;
using wc::PomodoroEngine;
using wc::Stopwatch;

// --- Stopwatch ---

void test_stopwatch_start_pause_resume(void) {
    Stopwatch sw;
    TEST_ASSERT_FALSE(sw.running());
    TEST_ASSERT_EQUAL_UINT64(0, sw.elapsedMs(0));
    sw.start(1000);
    TEST_ASSERT_TRUE(sw.running());
    TEST_ASSERT_EQUAL_UINT64(0, sw.elapsedMs(1000));
    TEST_ASSERT_EQUAL_UINT64(2500, sw.elapsedMs(3500));
    sw.toggle(3500);  // pause
    TEST_ASSERT_FALSE(sw.running());
    TEST_ASSERT_EQUAL_UINT64(2500, sw.elapsedMs(9000));  // frozen while paused
    sw.toggle(9000);  // resume
    TEST_ASSERT_TRUE(sw.running());
    TEST_ASSERT_EQUAL_UINT64(2500, sw.elapsedMs(9000));
    TEST_ASSERT_EQUAL_UINT64(4500, sw.elapsedMs(11000));
    sw.reset();
    TEST_ASSERT_FALSE(sw.running());
    TEST_ASSERT_EQUAL_UINT64(0, sw.elapsedMs(11000));
}

void test_stopwatch_wrap_around(void) {
    // millis() wraps at 2^32: started near the top, now wrapped past zero.
    Stopwatch sw;
    sw.start(0xFFFFFF00u);
    TEST_ASSERT_EQUAL_UINT64(0x200, sw.elapsedMs(0x00000100u));  // 512 ms
}

// --- Countdown ---

void test_countdown_arm_run_finish(void) {
    Countdown cd;
    cd.arm(10000);  // 10 s
    TEST_ASSERT_FALSE(cd.running());
    TEST_ASSERT_EQUAL_UINT64(10000, cd.remainingMs(0));
    cd.toggle(0);
    TEST_ASSERT_TRUE(cd.running());
    TEST_ASSERT_EQUAL_UINT64(10000, cd.remainingMs(0));
    TEST_ASSERT_EQUAL_UINT64(4000, cd.remainingMs(6000));
    TEST_ASSERT_EQUAL_UINT64(0, cd.remainingMs(60000));  // clamps at zero
    cd.toggle(60000);  // pause past zero
    TEST_ASSERT_FALSE(cd.running());
    TEST_ASSERT_EQUAL_UINT64(0, cd.remainingMs(0));
    cd.toggle(0);  // finished: further toggles are no-ops
    TEST_ASSERT_FALSE(cd.running());
}

void test_countdown_pause_resume(void) {
    Countdown cd;
    cd.arm(10000);
    cd.toggle(0);  // start at t=0
    TEST_ASSERT_EQUAL_UINT64(7000, cd.remainingMs(3000));
    cd.toggle(3000);  // pause with 7 s left
    TEST_ASSERT_FALSE(cd.running());
    TEST_ASSERT_EQUAL_UINT64(7000, cd.remainingMs(99999));  // frozen
    cd.toggle(5000);  // resume
    TEST_ASSERT_TRUE(cd.running());
    TEST_ASSERT_EQUAL_UINT64(7000, cd.remainingMs(5000));
    TEST_ASSERT_EQUAL_UINT64(3000, cd.remainingMs(9000));
}

void test_countdown_reset_and_no_arm(void) {
    Countdown cd;
    cd.toggle(0);  // nothing armed -> no-op
    TEST_ASSERT_FALSE(cd.running());
    cd.arm(5000);
    cd.toggle(0);
    TEST_ASSERT_EQUAL_UINT64(5000, cd.remainingMs(0));
    cd.reset();
    TEST_ASSERT_FALSE(cd.running());
    TEST_ASSERT_EQUAL_UINT64(0, cd.totalMs());
}

// --- Pomodoro ---

void test_pomodoro_idle_shows_work_preset(void) {
    PomodoroEngine p;
    TEST_ASSERT_EQUAL_INT(static_cast<int>(PomodoroEngine::Phase::kIdle),
                          static_cast<int>(p.phase()));
    TEST_ASSERT_FALSE(p.running());
    TEST_ASSERT_EQUAL_UINT64(25 * 60000, p.phaseRemainingMs(0));  // preset 0 = 25/5
    TEST_ASSERT_EQUAL_UINT64(25 * 60000, p.phaseTotalMs());
}

void test_pomodoro_work_break_cycle(void) {
    PomodoroEngine p;
    p.selectPreset(0);  // 25/5
    p.start(0);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(PomodoroEngine::Phase::kWork),
                          static_cast<int>(p.phase()));
    TEST_ASSERT_EQUAL_UINT64(25 * 60000, p.phaseRemainingMs(0));
    // Work ends at 25 min; 1 min into the poll -> break with 4 min left.
    p.poll(26 * 60000);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(PomodoroEngine::Phase::kBreak),
                          static_cast<int>(p.phase()));
    TEST_ASSERT_EQUAL_UINT32(1, p.completedRounds());
    TEST_ASSERT_EQUAL_UINT64(4 * 60000, p.phaseRemainingMs(26 * 60000));
    // Break ends at 30 min; 1 min into the next poll -> work with 24 min left.
    p.poll(31 * 60000);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(PomodoroEngine::Phase::kWork),
                          static_cast<int>(p.phase()));
    TEST_ASSERT_EQUAL_UINT64(24 * 60000, p.phaseRemainingMs(31 * 60000));
}

void test_pomodoro_pause_resume(void) {
    PomodoroEngine p;
    p.start(0);
    TEST_ASSERT_EQUAL_UINT64(20 * 60000, p.phaseRemainingMs(5 * 60000));
    p.togglePause(5 * 60000);
    TEST_ASSERT_FALSE(p.running());
    TEST_ASSERT_EQUAL_UINT64(20 * 60000, p.phaseRemainingMs(99 * 60000));  // frozen
    p.togglePause(10 * 60000);  // resume
    TEST_ASSERT_TRUE(p.running());
    TEST_ASSERT_EQUAL_UINT64(20 * 60000, p.phaseRemainingMs(10 * 60000));
    TEST_ASSERT_EQUAL_UINT64(15 * 60000, p.phaseRemainingMs(15 * 60000));
}

void test_pomodoro_presets_and_stop(void) {
    PomodoroEngine p;
    p.selectPreset(1);  // 50/10
    TEST_ASSERT_EQUAL_UINT64(50 * 60000, p.phaseRemainingMs(0));
    p.selectPreset(9);  // clamped to last
    TEST_ASSERT_EQUAL_UINT64(90 * 60000, p.phaseRemainingMs(0));
    p.selectPreset(-1);  // clamped to first
    TEST_ASSERT_EQUAL_UINT64(25 * 60000, p.phaseRemainingMs(0));
    p.start(0);
    p.stop();
    TEST_ASSERT_EQUAL_INT(static_cast<int>(PomodoroEngine::Phase::kIdle),
                          static_cast<int>(p.phase()));
    TEST_ASSERT_FALSE(p.running());
    TEST_ASSERT_EQUAL_UINT32(0, p.completedRounds());
}

void setUp(void) {}
void tearDown(void) {}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_stopwatch_start_pause_resume);
    RUN_TEST(test_stopwatch_wrap_around);
    RUN_TEST(test_countdown_arm_run_finish);
    RUN_TEST(test_countdown_pause_resume);
    RUN_TEST(test_countdown_reset_and_no_arm);
    RUN_TEST(test_pomodoro_idle_shows_work_preset);
    RUN_TEST(test_pomodoro_work_break_cycle);
    RUN_TEST(test_pomodoro_pause_resume);
    RUN_TEST(test_pomodoro_presets_and_stop);
    return UNITY_END();
}