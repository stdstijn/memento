#pragma once

#include "memento_types.hpp"

#include <etl/enum_type.h>
#include <etl/span.h>

#include <cstdint>

namespace memento
{

// A failure the user can act on. Failures that cannot be fixed by the user (or cannot be shown,
// like a missing display) are not listed here; they stay in the log.
struct FrameProblem
{
    enum enum_type
    {
        None,
        CardUnreadable,
        PhotoUnreadable,
        PortalNoCard,
        PortalNoWifi,
    };

    ETL_DECLARE_ENUM_TYPE(FrameProblem, std::uint8_t)
    ETL_ENUM_TYPE(None, "None")
    ETL_ENUM_TYPE(CardUnreadable, "CardUnreadable")
    ETL_ENUM_TYPE(PhotoUnreadable, "PhotoUnreadable")
    ETL_ENUM_TYPE(PortalNoCard, "PortalNoCard")
    ETL_ENUM_TYPE(PortalNoWifi, "PortalNoWifi")
    ETL_END_ENUM_TYPE
};

// Only a button press is worth a panel refresh (about 30 s); a timer wake keeps the photo and
// leaves the problem in the log. problem_on_panel is the problem the panel already shows (None
// when it shows something else), so pressing again does not redraw the same message.
[[nodiscard]] bool should_show_problem(
    FrameProblem problem,
    WakeReason wake_reason,
    FrameProblem problem_on_panel);

// The message for InkplateDisplay::show_message; empty for None.
[[nodiscard]] etl::span<const char* const> problem_lines(FrameProblem problem);

} // namespace memento
