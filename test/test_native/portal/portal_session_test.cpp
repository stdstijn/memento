#include "portal_session.hpp"

#include <unity.h>

#include <cstdint>

namespace
{

constexpr std::uint32_t session_start_milliseconds = 1000;
constexpr std::uint32_t one_millisecond = 1;

} // namespace

void test_portal_session_continues_while_active()
{
    const std::uint32_t now =
        session_start_milliseconds + memento::portal_idle_timeout_milliseconds;

    const std::uint32_t last_activity = now - one_millisecond;

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            session_start_milliseconds,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::None);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            now,
            session_start_milliseconds,
            last_activity,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::None);
}

void test_portal_session_ends_when_idle()
{
    const std::uint32_t idle_end =
        session_start_milliseconds + memento::portal_idle_timeout_milliseconds;

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            idle_end - one_millisecond,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::None);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            idle_end,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::Idle);
}

void test_portal_session_idle_timeout_restarts_after_activity()
{
    const std::uint32_t last_activity =
        session_start_milliseconds + memento::portal_idle_timeout_milliseconds / 2;

    const std::uint32_t idle_end = last_activity + memento::portal_idle_timeout_milliseconds;

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            idle_end - one_millisecond,
            session_start_milliseconds,
            last_activity,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::None);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            idle_end,
            session_start_milliseconds,
            last_activity,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::Idle);
}

void test_portal_session_ends_at_hard_cap()
{
    const std::uint32_t cap_end =
        session_start_milliseconds + memento::portal_session_limit_milliseconds;

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            cap_end - one_millisecond,
            session_start_milliseconds,
            cap_end - one_millisecond,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::None);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            cap_end,
            session_start_milliseconds,
            cap_end,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::HardCap);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            cap_end,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::HardCap);
}

void test_portal_session_ends_on_button()
{
    const std::uint32_t cap_end =
        session_start_milliseconds + memento::portal_session_limit_milliseconds;

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            session_start_milliseconds,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::Short,
            memento::FinishRequest::None) == memento::PortalExitReason::Button);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            session_start_milliseconds,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::Long,
            memento::FinishRequest::None) == memento::PortalExitReason::Button);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            cap_end,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::Short,
            memento::FinishRequest::None) == memento::PortalExitReason::Button);
}

void test_portal_session_ends_on_finish_request()
{
    const std::uint32_t cap_end =
        session_start_milliseconds + memento::portal_session_limit_milliseconds;

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            session_start_milliseconds,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::None,
            memento::FinishRequest::Requested) == memento::PortalExitReason::Finished);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            cap_end,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::None,
            memento::FinishRequest::Requested) == memento::PortalExitReason::Finished);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            session_start_milliseconds,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::Short,
            memento::FinishRequest::Requested) == memento::PortalExitReason::Button);
}

void test_portal_session_ends_on_show_photo_request()
{
    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            session_start_milliseconds,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::None,
            memento::FinishRequest::ShowPhoto) == memento::PortalExitReason::Finished);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            session_start_milliseconds,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::Long,
            memento::FinishRequest::ShowPhoto) == memento::PortalExitReason::Button);
}

void test_portal_session_ends_on_firmware_update()
{
    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            session_start_milliseconds,
            session_start_milliseconds,
            session_start_milliseconds,
            memento::ButtonAction::None,
            memento::FinishRequest::FirmwareUpdated) == memento::PortalExitReason::Finished);
}

void test_portal_session_survives_millis_wrap()
{
    constexpr std::uint32_t start_before_wrap = UINT32_MAX - 500;
    const std::uint32_t idle_end = start_before_wrap + memento::portal_idle_timeout_milliseconds;
    const std::uint32_t cap_end = start_before_wrap + memento::portal_session_limit_milliseconds;

    TEST_ASSERT_TRUE(idle_end < start_before_wrap);
    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            idle_end - one_millisecond,
            start_before_wrap,
            start_before_wrap,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::None);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            idle_end,
            start_before_wrap,
            start_before_wrap,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::Idle);

    TEST_ASSERT_TRUE(
        memento::portal_exit_reason(
            cap_end,
            start_before_wrap,
            cap_end,
            memento::ButtonAction::None,
            memento::FinishRequest::None) == memento::PortalExitReason::HardCap);
}

void run_portal_session_tests()
{
    RUN_TEST(test_portal_session_continues_while_active);
    RUN_TEST(test_portal_session_ends_when_idle);
    RUN_TEST(test_portal_session_idle_timeout_restarts_after_activity);
    RUN_TEST(test_portal_session_ends_at_hard_cap);
    RUN_TEST(test_portal_session_ends_on_button);
    RUN_TEST(test_portal_session_ends_on_finish_request);
    RUN_TEST(test_portal_session_ends_on_show_photo_request);
    RUN_TEST(test_portal_session_ends_on_firmware_update);
    RUN_TEST(test_portal_session_survives_millis_wrap);
}
