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

void test_wake_policy_reads_the_saved_interval_only_at_power_on()
{
    TEST_ASSERT_TRUE(memento::reads_saved_interval(memento::WakeReason::PowerOn));
    TEST_ASSERT_FALSE(memento::reads_saved_interval(memento::WakeReason::WatchdogReset));
    TEST_ASSERT_FALSE(memento::reads_saved_interval(memento::WakeReason::Unknown));
}

void run_wake_policy_tests()
{
    RUN_TEST(test_wake_policy);
    RUN_TEST(test_wake_policy_reads_the_saved_interval_only_at_power_on);
}
