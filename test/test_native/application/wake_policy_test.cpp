#include "wake_policy.hpp"

#include <unity.h>

void test_wake_policy()
{
    TEST_ASSERT_TRUE(
        memento::mode_for_wake(memento::WakeReason::PowerOn, memento::ButtonAction::None) ==
        memento::ApplicationMode::SleepOnly);

    TEST_ASSERT_TRUE(
        memento::mode_for_wake(memento::WakeReason::Timer, memento::ButtonAction::None) ==
        memento::ApplicationMode::Cycle);

    TEST_ASSERT_TRUE(
        memento::mode_for_wake(memento::WakeReason::Button, memento::ButtonAction::Tap) ==
        memento::ApplicationMode::SleepOnly);

    TEST_ASSERT_TRUE(
        memento::mode_for_wake(memento::WakeReason::Button, memento::ButtonAction::Short) ==
        memento::ApplicationMode::Cycle);

    TEST_ASSERT_TRUE(
        memento::mode_for_wake(memento::WakeReason::Button, memento::ButtonAction::None) ==
        memento::ApplicationMode::Cycle);

    TEST_ASSERT_TRUE(
        memento::mode_for_wake(memento::WakeReason::Button, memento::ButtonAction::Long) ==
        memento::ApplicationMode::Portal);

    TEST_ASSERT_TRUE(
        memento::mode_for_wake(memento::WakeReason::WatchdogReset, memento::ButtonAction::None) ==
        memento::ApplicationMode::SleepOnly);

    TEST_ASSERT_TRUE(
        memento::mode_for_wake(memento::WakeReason::Unknown, memento::ButtonAction::None) ==
        memento::ApplicationMode::SleepOnly);
}

void test_wake_policy_button_action_from_the_hold_time()
{
    using memento::button_action_for;
    using memento::ButtonAction;

    TEST_ASSERT_TRUE(button_action_for(0) == ButtonAction::Tap);
    TEST_ASSERT_TRUE(button_action_for(999) == ButtonAction::Tap);
    TEST_ASSERT_TRUE(button_action_for(1000) == ButtonAction::Short);
    TEST_ASSERT_TRUE(button_action_for(4999) == ButtonAction::Short);
    TEST_ASSERT_TRUE(button_action_for(5000) == ButtonAction::Long);
}

void test_wake_policy_remaining_sleep_keeps_the_planned_wake()
{
    using memento::remaining_sleep_seconds;

    TEST_ASSERT_EQUAL_UINT32(60, remaining_sleep_seconds(60));
    TEST_ASSERT_EQUAL_UINT32(3600, remaining_sleep_seconds(3600));
    TEST_ASSERT_EQUAL_UINT32(172800, remaining_sleep_seconds(172800));
}

void test_wake_policy_remaining_sleep_is_at_least_a_minute()
{
    using memento::remaining_sleep_seconds;

    TEST_ASSERT_EQUAL_UINT32(60, remaining_sleep_seconds(0));
    TEST_ASSERT_EQUAL_UINT32(60, remaining_sleep_seconds(59));
}

void test_wake_policy_remaining_sleep_without_a_plausible_planned_wake()
{
    using memento::default_interval_seconds;
    using memento::remaining_sleep_seconds;

    TEST_ASSERT_EQUAL_UINT32(default_interval_seconds, remaining_sleep_seconds(etl::nullopt));
    TEST_ASSERT_EQUAL_UINT32(default_interval_seconds, remaining_sleep_seconds(172801));
}

void test_wake_policy_reads_the_saved_interval_only_at_power_on()
{
    TEST_ASSERT_TRUE(memento::reads_saved_interval(memento::WakeReason::PowerOn));
    TEST_ASSERT_FALSE(memento::reads_saved_interval(memento::WakeReason::WatchdogReset));
    TEST_ASSERT_FALSE(memento::reads_saved_interval(memento::WakeReason::Unknown));
}

void test_wake_policy_battery_hold_starts_at_15_percent()
{
    using memento::battery_hold_after;
    using memento::BatteryHold;

    TEST_ASSERT_TRUE(battery_hold_after(BatteryHold::Off, 16) == BatteryHold::Off);
    TEST_ASSERT_TRUE(battery_hold_after(BatteryHold::Off, 15) == BatteryHold::On);
    TEST_ASSERT_TRUE(battery_hold_after(BatteryHold::Off, 0) == BatteryHold::On);
}

void test_wake_policy_battery_hold_ends_only_at_30_percent()
{
    using memento::battery_hold_after;
    using memento::BatteryHold;

    TEST_ASSERT_TRUE(battery_hold_after(BatteryHold::On, 16) == BatteryHold::On);
    TEST_ASSERT_TRUE(battery_hold_after(BatteryHold::On, 29) == BatteryHold::On);
    TEST_ASSERT_TRUE(battery_hold_after(BatteryHold::On, 30) == BatteryHold::Off);
    TEST_ASSERT_TRUE(battery_hold_after(BatteryHold::On, 95) == BatteryHold::Off);
}

void test_wake_policy_battery_hold_never_holds_without_a_battery()
{
    using memento::battery_hold_after;
    using memento::BatteryHold;

    TEST_ASSERT_TRUE(battery_hold_after(BatteryHold::Off, etl::nullopt) == BatteryHold::Off);
    TEST_ASSERT_TRUE(battery_hold_after(BatteryHold::On, etl::nullopt) == BatteryHold::Off);
}

void run_wake_policy_tests()
{
    RUN_TEST(test_wake_policy);
    RUN_TEST(test_wake_policy_button_action_from_the_hold_time);
    RUN_TEST(test_wake_policy_remaining_sleep_keeps_the_planned_wake);
    RUN_TEST(test_wake_policy_remaining_sleep_is_at_least_a_minute);
    RUN_TEST(test_wake_policy_remaining_sleep_without_a_plausible_planned_wake);
    RUN_TEST(test_wake_policy_reads_the_saved_interval_only_at_power_on);
    RUN_TEST(test_wake_policy_battery_hold_starts_at_15_percent);
    RUN_TEST(test_wake_policy_battery_hold_ends_only_at_30_percent);
    RUN_TEST(test_wake_policy_battery_hold_never_holds_without_a_battery);
}
