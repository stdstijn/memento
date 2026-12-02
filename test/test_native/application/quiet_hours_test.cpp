#include "quiet_hours.hpp"

#include <unity.h>

#include <cstdint>
#include <cstdlib>
#include <ctime>

using memento::local_second_of_day;
using memento::quiet_sleep_seconds;
using memento::QuietHours;
using memento::sleep_seconds_for;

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
void test_sleep_keeps_the_interval_without_quiet_hours();
void test_sleep_keeps_the_interval_without_a_rule_or_a_clock();
void test_sleep_stretches_the_interval_into_the_quiet_hours_by_the_local_time();
void test_local_time_follows_the_rule_through_the_year();
void test_local_time_follows_the_daylight_saving_change();
void test_local_time_handles_other_rules_and_leaves_tz_unset();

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

// 2026-01-15 and 2026-07-15 at 12:00 UTC.
constexpr std::time_t winter_noon_utc = 1768478400;
constexpr std::time_t summer_noon_utc = 1784116800;
// The last second before, and the first second of, the central European spring-forward at 01:00 UTC
// on 2026-03-29.
constexpr std::time_t before_spring_forward_utc = 1774745999;
constexpr std::time_t at_spring_forward_utc = 1774746000;

memento::FrameState state_with_quiet_hours(std::uint32_t interval_seconds)
{
    memento::FrameState state;
    state.interval_seconds = interval_seconds;
    state.quiet_start_hour = 22;
    state.quiet_end_hour = 7;
    state.time_zone_rule = "CET-1CEST,M3.5.0,M10.5.0/3";
    return state;
}

void test_sleep_keeps_the_interval_without_quiet_hours()
{
    memento::FrameState state = state_with_quiet_hours(12 * hour);
    state.quiet_end_hour = state.quiet_start_hour;

    TEST_ASSERT_EQUAL_UINT32(12 * hour, sleep_seconds_for(state, winter_noon_utc));
}

void test_sleep_keeps_the_interval_without_a_rule_or_a_clock()
{
    memento::FrameState no_rule = state_with_quiet_hours(12 * hour);
    no_rule.time_zone_rule.clear();
    TEST_ASSERT_EQUAL_UINT32(12 * hour, sleep_seconds_for(no_rule, winter_noon_utc));

    const memento::FrameState with_rule = state_with_quiet_hours(12 * hour);
    TEST_ASSERT_EQUAL_UINT32(12 * hour, sleep_seconds_for(with_rule, etl::nullopt));
}

void test_sleep_stretches_the_interval_into_the_quiet_hours_by_the_local_time()
{
    // 13:00 in Amsterdam in winter. Twelve hours later is 01:00, inside 22 to 7, so the wake moves
    // to 07:00: six more hours. Three hours later is 16:00, outside, so it stays.
    TEST_ASSERT_EQUAL_UINT32(
        18 * hour,
        sleep_seconds_for(state_with_quiet_hours(12 * hour), winter_noon_utc));
    TEST_ASSERT_EQUAL_UINT32(
        3 * hour,
        sleep_seconds_for(state_with_quiet_hours(3 * hour), winter_noon_utc));
}

void test_local_time_follows_the_rule_through_the_year()
{
    const memento::TimeZoneRule amsterdam("CET-1CEST,M3.5.0,M10.5.0/3");
    const memento::TimeZoneRule new_york("EST5EDT,M3.2.0,M11.1.0");

    TEST_ASSERT_EQUAL_UINT32(13 * hour, local_second_of_day(winter_noon_utc, amsterdam));
    TEST_ASSERT_EQUAL_UINT32(14 * hour, local_second_of_day(summer_noon_utc, amsterdam));
    TEST_ASSERT_EQUAL_UINT32(7 * hour, local_second_of_day(winter_noon_utc, new_york));
    TEST_ASSERT_EQUAL_UINT32(8 * hour, local_second_of_day(summer_noon_utc, new_york));
}

void test_local_time_follows_the_daylight_saving_change()
{
    const memento::TimeZoneRule amsterdam("CET-1CEST,M3.5.0,M10.5.0/3");

    TEST_ASSERT_EQUAL_UINT32(
        1 * hour + 59 * minute + 59,
        local_second_of_day(before_spring_forward_utc, amsterdam));
    TEST_ASSERT_EQUAL_UINT32(3 * hour, local_second_of_day(at_spring_forward_utc, amsterdam));
}

void test_local_time_handles_other_rules_and_leaves_tz_unset()
{
    unsetenv("TZ");

    TEST_ASSERT_EQUAL_UINT32(
        17 * hour + 45 * minute,
        local_second_of_day(winter_noon_utc, memento::TimeZoneRule("<+0545>-5:45")));
    TEST_ASSERT_EQUAL_UINT32(
        12 * hour,
        local_second_of_day(winter_noon_utc, memento::TimeZoneRule("UTC0")));

    // The RTC keeps UTC everywhere else, so the conversion must not leave its rule behind.
    TEST_ASSERT_NULL(getenv("TZ"));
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
    RUN_TEST(test_sleep_keeps_the_interval_without_quiet_hours);
    RUN_TEST(test_sleep_keeps_the_interval_without_a_rule_or_a_clock);
    RUN_TEST(test_sleep_stretches_the_interval_into_the_quiet_hours_by_the_local_time);
    RUN_TEST(test_local_time_follows_the_rule_through_the_year);
    RUN_TEST(test_local_time_follows_the_daylight_saving_change);
    RUN_TEST(test_local_time_handles_other_rules_and_leaves_tz_unset);
}
