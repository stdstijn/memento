#include "error_policy.hpp"

#include <etl/array.h>

namespace memento
{

namespace
{

constexpr etl::array card_unreadable_lines{
    "SD card not readable.",
    "Check the card, then hold",
    "the button until green.",
};

constexpr etl::array photo_unreadable_lines{
    "A photo could not be shown.",
    "Hold the button until green",
    "for another photo.",
};

constexpr etl::array portal_no_card_lines{
    "The portal could not start.",
    "Check the card, then hold",
    "the button until blue.",
};

constexpr etl::array portal_no_wifi_lines{
    "Wi-Fi could not start.",
    "Hold the button until blue",
    "to try again.",
};

} // namespace

bool should_show_problem(
    FrameProblem problem,
    WakeReason wake_reason,
    FrameProblem problem_on_panel)
{
    if (problem == FrameProblem::None)
    {
        return false;
    }

    if (wake_reason != WakeReason::Button)
    {
        return false;
    }

    return problem != problem_on_panel;
}

etl::span<const char* const> problem_lines(FrameProblem problem)
{
    switch (problem)
    {
        case FrameProblem::CardUnreadable:
        {
            return card_unreadable_lines;
        }
        case FrameProblem::PhotoUnreadable:
        {
            return photo_unreadable_lines;
        }
        case FrameProblem::PortalNoCard:
        {
            return portal_no_card_lines;
        }
        case FrameProblem::PortalNoWifi:
        {
            return portal_no_wifi_lines;
        }
        case FrameProblem::None:
        default:
        {
            return {};
        }
    }
}

} // namespace memento
