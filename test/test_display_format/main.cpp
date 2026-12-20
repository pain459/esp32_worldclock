// Host-side tests for the display renderer (CLK-003, CLK-301/302 support).
// Run: pio test -e native
#include <unity.h>

#include <cstdint>

#include "ui/DisplayRenderer.h"

using wc::DisplayRenderer;
using wc::ZoneTime;

static ZoneTime zoneAt(int hour, int minute) {
    ZoneTime z{};
    z.hour = hour;
    z.minute = minute;
    return z;
}

void test_digit_font(void) {
    TEST_ASSERT_EQUAL_UINT8(0x3f, DisplayRenderer::digitSegment('0'));
    TEST_ASSERT_EQUAL_UINT8(0x06, DisplayRenderer::digitSegment('1'));
    TEST_ASSERT_EQUAL_UINT8(0x6f, DisplayRenderer::digitSegment('9'));
    TEST_ASSERT_EQUAL_UINT8(0x40, DisplayRenderer::digitSegment('-'));
    TEST_ASSERT_EQUAL_UINT8(0x00, DisplayRenderer::digitSegment(' '));
    TEST_ASSERT_EQUAL_UINT8(0x00, DisplayRenderer::digitSegment('?'));
}

void test_hhmm_leading_zeros(void) {
    std::uint8_t seg[4];
    DisplayRenderer::hhmmToSegments(5, 30, seg);  // 05:30
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), seg[0]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('5'), seg[1]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('3'), seg[2]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), seg[3]);
    // Midnight
    DisplayRenderer::hhmmToSegments(0, 0, seg);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), seg[0]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), seg[1]);
    // 23:59
    DisplayRenderer::hhmmToSegments(23, 59, seg);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('2'), seg[0]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('3'), seg[1]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('5'), seg[2]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('9'), seg[3]);
}

void test_render_dual_layout(void) {
    std::uint8_t frame[16];
    DisplayRenderer::renderDual(zoneAt(5, 30), zoneAt(23, 5), frame);  // IST 0530, ET 2305
    // IST on digits 0-3 (even indices 0,2,4,6); decimal dot on the 2nd digit
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), frame[0]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('5') | DisplayRenderer::kDotBit, frame[2]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('3'), frame[4]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), frame[6]);
    // Market on digits 4-7 (even indices 8,10,12,14); decimal dot on the 2nd digit
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('2'), frame[8]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('3') | DisplayRenderer::kDotBit, frame[10]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), frame[12]);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('5'), frame[14]);
    // Dot ONLY on the second digit of each group (HH.MM HH.MM separator)
    for (int i = 0; i < 8; ++i) {
        const std::uint8_t expectDot = (i == 1 || i == 5) ? 0x80 : 0x00;
        TEST_ASSERT_EQUAL_UINT8(expectDot, frame[2 * i] & 0x80);
    }
    // LED bytes cleared by the renderer
    for (int i = 1; i < 16; i += 2) {
        TEST_ASSERT_EQUAL_UINT8(0, frame[i]);
    }
}

void test_render_no_time(void) {
    std::uint8_t frame[16];
    DisplayRenderer::renderNoTime(frame);
    for (int i = 0; i < 8; ++i) {
        TEST_ASSERT_EQUAL_UINT8(0x40, frame[2 * i]);  // all dashes
    }
    for (int i = 1; i < 16; i += 2) {
        TEST_ASSERT_EQUAL_UINT8(0, frame[i]);
    }
}

void test_render_timer(void) {
    std::uint8_t frame[16];
    // 01:23:45.67 -> HH MM SS CC across the eight digits
    const std::uint64_t ms = 1ull * 3600000 + 23ull * 60000 + 45ull * 1000 + 670;
    DisplayRenderer::renderTimer(ms, frame);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), frame[0] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('1'), frame[2] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('2'), frame[4] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('3'), frame[6] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('4'), frame[8] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('5'), frame[10] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('6'), frame[12] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('7'), frame[14] & 0x7f);
    // Dots separate the four groups; first digit has none
    TEST_ASSERT_EQUAL_UINT8(0, frame[0] & 0x80);
    TEST_ASSERT_EQUAL_UINT8(0x80, frame[2] & 0x80);
    TEST_ASSERT_EQUAL_UINT8(0x80, frame[6] & 0x80);
    TEST_ASSERT_EQUAL_UINT8(0x80, frame[10] & 0x80);
    TEST_ASSERT_EQUAL_UINT8(0, frame[12] & 0x80);
    // LED bytes cleared
    for (int i = 1; i < 16; i += 2) {
        TEST_ASSERT_EQUAL_UINT8(0, frame[i]);
    }
    // Zero state
    DisplayRenderer::renderTimer(0, frame);
    for (int i = 0; i < 8; ++i) {
        TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), frame[2 * i] & 0x7f);
    }
}

void test_render_date(void) {
    std::uint8_t frame[16];
    DisplayRenderer::renderDate(2026, 12, 20, frame);  // 2026.12.20
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('2'), frame[0] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), frame[2] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('2'), frame[4] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('6'), frame[6] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('1'), frame[8] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('2'), frame[10] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('2'), frame[12] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(DisplayRenderer::digitSegment('0'), frame[14] & 0x7f);
    TEST_ASSERT_EQUAL_UINT8(0x80, frame[6] & 0x80);   // YYYY.MM
    TEST_ASSERT_EQUAL_UINT8(0x80, frame[10] & 0x80);  // .DD
    TEST_ASSERT_EQUAL_UINT8(0, frame[0] & 0x80);
    for (int i = 1; i < 16; i += 2) {
        TEST_ASSERT_EQUAL_UINT8(0, frame[i]);
    }
}

void setUp(void) {}
void tearDown(void) {}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_digit_font);
    RUN_TEST(test_hhmm_leading_zeros);
    RUN_TEST(test_render_dual_layout);
    RUN_TEST(test_render_no_time);
    RUN_TEST(test_render_timer);
    RUN_TEST(test_render_date);
    return UNITY_END();
}
