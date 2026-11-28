#include "error_policy.hpp"

#include <etl/array.h>

#include <unity.h>

#include <cstddef>
#include <cstring>

namespace
{

using memento::FrameProblem;
using memento::WakeReason;

// The panel message is centered at text scale 3: 32 characters per line, 7 lines.
constexpr std::size_t panel_max_line_characters = 32;
constexpr std::size_t panel_max_lines = 7;

constexpr char default_wifi_password[] = "memoment";

constexpr etl::array<FrameProblem, 4> shown_problems{
    FrameProblem::CardUnreadable,
    FrameProblem::PhotoUnreadable,
    FrameProblem::PortalNoCard,
    FrameProblem::PortalNoWifi,
};

constexpr etl::array<WakeReason, 4> wake_reasons_without_press{
    WakeReason::PowerOn,
    WakeReason::Timer,
    WakeReason::WatchdogReset,
    WakeReason::Unknown,
};

} // namespace

void test_problem_is_shown_on_a_button_wake()
{
    for (const FrameProblem problem : shown_problems)
    {
        TEST_ASSERT_TRUE(
            memento::should_show_problem(problem, WakeReason::Button, FrameProblem::None));
    }
}

void test_problem_is_not_shown_on_other_wakes()
{
    for (const FrameProblem problem : shown_problems)
    {
        for (const WakeReason wake_reason : wake_reasons_without_press)
        {
            TEST_ASSERT_FALSE(
                memento::should_show_problem(problem, wake_reason, FrameProblem::None));
        }
    }
}

void test_no_problem_is_never_shown()
{
    TEST_ASSERT_FALSE(
        memento::should_show_problem(FrameProblem::None, WakeReason::Button, FrameProblem::None));
}

void test_problem_already_on_the_panel_is_not_shown_again()
{
    for (const FrameProblem problem : shown_problems)
    {
        TEST_ASSERT_FALSE(memento::should_show_problem(problem, WakeReason::Button, problem));
    }
}

void test_other_problem_on_the_panel_is_replaced()
{
    TEST_ASSERT_TRUE(
        memento::should_show_problem(
            FrameProblem::PhotoUnreadable,
            WakeReason::Button,
            FrameProblem::CardUnreadable));
}

void test_problem_lines_fit_the_panel()
{
    for (const FrameProblem problem : shown_problems)
    {
        const auto lines = memento::problem_lines(problem);

        TEST_ASSERT_TRUE(lines.size() > 0);
        TEST_ASSERT_TRUE(lines.size() <= panel_max_lines);

        for (const char* line : lines)
        {
            TEST_ASSERT_TRUE(std::strlen(line) > 0);
            TEST_ASSERT_TRUE(std::strlen(line) <= panel_max_line_characters);
        }
    }
}

void test_no_problem_has_no_lines()
{
    TEST_ASSERT_EQUAL_UINT32(0, memento::problem_lines(FrameProblem::None).size());
}

void test_problem_lines_do_not_contain_the_password()
{
    for (const FrameProblem problem : shown_problems)
    {
        for (const char* line : memento::problem_lines(problem))
        {
            TEST_ASSERT_NULL(std::strstr(line, default_wifi_password));
        }
    }
}

void run_error_policy_tests()
{
    RUN_TEST(test_problem_is_shown_on_a_button_wake);
    RUN_TEST(test_problem_is_not_shown_on_other_wakes);
    RUN_TEST(test_no_problem_is_never_shown);
    RUN_TEST(test_problem_already_on_the_panel_is_not_shown_again);
    RUN_TEST(test_other_problem_on_the_panel_is_replaced);
    RUN_TEST(test_problem_lines_fit_the_panel);
    RUN_TEST(test_no_problem_has_no_lines);
    RUN_TEST(test_problem_lines_do_not_contain_the_password);
}
