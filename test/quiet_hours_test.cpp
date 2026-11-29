#include "quiet_hours.hpp"

#include <unity.h>

#include <cstdint>

using memento::quiet_sleep_seconds;
using memento::QuietHours;

namespace
{

constexpr std::uint32_t hour = 3600;
constexpr std::uint32_t minute = 60;
constexpr QuietHours night{22, 7};

} // namespace

void test_quiet_hours_keep_an_interval_that_ends_outside_them();
void test_quiet_hours_stretch_a_wake_after_midnight_to_their_end();
void test_quiet_hours_stretch_a_wake_before_midnight_to_their_end();
void test_quiet_hours_include_their_start_and_exclude_their_end();
void test_quiet_hours_work_without_wrapping_past_midnight();
void test_quiet_hours_stretch_a_whole_day_interval();
void test_quiet_hours_with_equal_hours_are_empty();

void test_quiet_hours_keep_an_interval_that_ends_outside_them()
{
    TEST_ASSERT_EQUAL_UINT32(6 * hour, quiet_sleep_seconds(12 * hour, 6 * hour, night));
    TEST_ASSERT_EQUAL_UINT32(3 * hour, quiet_sleep_seconds(7 * hour, 3 * hour, night));
}

void test_quiet_hours_stretch_a_wake_after_midnight_to_their_end()
{
    // 21:00 + 6 h is 03:00; the frame waits 4 h more, until 07:00.
    TEST_ASSERT_EQUAL_UINT32(10 * hour, quiet_sleep_seconds(21 * hour, 6 * hour, night));
    // 23:30 + 3 h is 02:30.
    TEST_ASSERT_EQUAL_UINT32(
        7 * hour + 30 * minute,
        quiet_sleep_seconds(23 * hour + 30 * minute, 3 * hour, night));
}

void test_quiet_hours_stretch_a_wake_before_midnight_to_their_end()
{
    // 17:00 + 6 h is 23:00; 8 h more until 07:00.
    TEST_ASSERT_EQUAL_UINT32(14 * hour, quiet_sleep_seconds(17 * hour, 6 * hour, night));
}

void test_quiet_hours_include_their_start_and_exclude_their_end()
{
    TEST_ASSERT_EQUAL_UINT32(15 * hour, quiet_sleep_seconds(16 * hour, 6 * hour, night));
    TEST_ASSERT_EQUAL_UINT32(6 * hour, quiet_sleep_seconds(1 * hour, 6 * hour, night));
    TEST_ASSERT_EQUAL_UINT32(6 * hour + 1, quiet_sleep_seconds(1 * hour - 1, 6 * hour, night));
}

void test_quiet_hours_work_without_wrapping_past_midnight()
{
    constexpr QuietHours early{1, 5};
    TEST_ASSERT_EQUAL_UINT32(6 * hour, quiet_sleep_seconds(23 * hour, 3 * hour, early));
    TEST_ASSERT_EQUAL_UINT32(3 * hour, quiet_sleep_seconds(20 * hour, 3 * hour, early));
}

void test_quiet_hours_stretch_a_whole_day_interval()
{
    // 23:30 + 24 h is 23:30 the next day, inside the quiet hours.
    TEST_ASSERT_EQUAL_UINT32(
        31 * hour + 30 * minute,
        quiet_sleep_seconds(23 * hour + 30 * minute, 24 * hour, night));
    TEST_ASSERT_EQUAL_UINT32(24 * hour, quiet_sleep_seconds(9 * hour, 24 * hour, night));
}

void test_quiet_hours_with_equal_hours_are_empty()
{
    constexpr QuietHours empty{7, 7};
    TEST_ASSERT_EQUAL_UINT32(6 * hour, quiet_sleep_seconds(1 * hour, 6 * hour, empty));
}

void run_quiet_hours_tests()
{
    RUN_TEST(test_quiet_hours_keep_an_interval_that_ends_outside_them);
    RUN_TEST(test_quiet_hours_stretch_a_wake_after_midnight_to_their_end);
    RUN_TEST(test_quiet_hours_stretch_a_wake_before_midnight_to_their_end);
    RUN_TEST(test_quiet_hours_include_their_start_and_exclude_their_end);
    RUN_TEST(test_quiet_hours_work_without_wrapping_past_midnight);
    RUN_TEST(test_quiet_hours_stretch_a_whole_day_interval);
    RUN_TEST(test_quiet_hours_with_equal_hours_are_empty);
}
