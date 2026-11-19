#pragma once

#include "memento_types.hpp"

#include <etl/enum_type.h>

#include <cstdint>

namespace memento
{

#ifdef MEMENTO_PORTAL_TEST_TIMES
// Test-only build: short limits so the exits and the backstop can be watched on the board.
inline constexpr std::uint32_t portal_idle_timeout_milliseconds = 60 * 1000;
inline constexpr std::uint32_t portal_session_limit_milliseconds = 120 * 1000;
inline constexpr std::uint32_t portal_backstop_milliseconds = 180 * 1000;
#else
inline constexpr std::uint32_t portal_idle_timeout_milliseconds = 10 * 60 * 1000;
inline constexpr std::uint32_t portal_session_limit_milliseconds = 30 * 60 * 1000;
// A hung session loop never reaches the hard-cap exit, so an independent timer must end it.
inline constexpr std::uint32_t portal_backstop_milliseconds = 35 * 60 * 1000;
#endif

struct PortalExitReason
{
    enum enum_type
    {
        None,
        Idle,
        HardCap,
        Button,
    };

    ETL_DECLARE_ENUM_TYPE(PortalExitReason, std::uint8_t)
    ETL_ENUM_TYPE(None, "None")
    ETL_ENUM_TYPE(Idle, "Idle")
    ETL_ENUM_TYPE(HardCap, "HardCap")
    ETL_ENUM_TYPE(Button, "Button")
    ETL_END_ENUM_TYPE
};

// Decides whether the portal session ends. Times are `millis()` values; the math stays correct
// across a `millis()` wrap. Any button action other than None ends the session; a press wins over
// the hard cap, and the hard cap wins over idle.
[[nodiscard]] PortalExitReason portal_exit_reason(
    std::uint32_t now_milliseconds,
    std::uint32_t start_milliseconds,
    std::uint32_t last_activity_milliseconds,
    ButtonAction button);

} // namespace memento
