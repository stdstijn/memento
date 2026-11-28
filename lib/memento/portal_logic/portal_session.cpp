#include "portal_session.hpp"

namespace memento
{

PortalExitReason portal_exit_reason(
    std::uint32_t now_milliseconds,
    std::uint32_t start_milliseconds,
    std::uint32_t last_activity_milliseconds,
    ButtonAction button,
    FinishRequest finish)
{
    // Unsigned subtraction gives the elapsed time even when `millis()` wrapped in between.
    const std::uint32_t session_milliseconds = now_milliseconds - start_milliseconds;
    const std::uint32_t idle_milliseconds = now_milliseconds - last_activity_milliseconds;

    if (button != ButtonAction::None)
    {
        return PortalExitReason::Button;
    }
    if (finish == FinishRequest::Requested)
    {
        return PortalExitReason::Finished;
    }
    if (session_milliseconds >= portal_session_limit_milliseconds)
    {
        return PortalExitReason::HardCap;
    }
    if (idle_milliseconds >= portal_idle_timeout_milliseconds)
    {
        return PortalExitReason::Idle;
    }

    return PortalExitReason::None;
}

} // namespace memento
