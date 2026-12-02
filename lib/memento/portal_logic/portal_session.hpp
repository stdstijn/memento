#pragma once

#include "memento_types.hpp"

#include <etl/enum_type.h>

#include <cstdint>

namespace memento
{

inline constexpr std::uint32_t portal_idle_timeout_milliseconds = 10 * 60 * 1000;
inline constexpr std::uint32_t portal_session_limit_milliseconds = 30 * 60 * 1000;
// A hung session loop never reaches the hard-cap exit, so an independent timer must end it.
inline constexpr std::uint32_t portal_backstop_milliseconds = 35 * 60 * 1000;

struct PortalExitReason
{
    enum enum_type
    {
        None,
        Idle,
        HardCap,
        Button,
        Finished,
    };

    ETL_DECLARE_ENUM_TYPE(PortalExitReason, std::uint8_t)
    ETL_ENUM_TYPE(None, "None")
    ETL_ENUM_TYPE(Idle, "Idle")
    ETL_ENUM_TYPE(HardCap, "HardCap")
    ETL_ENUM_TYPE(Button, "Button")
    ETL_ENUM_TYPE(Finished, "Finished")
    ETL_END_ENUM_TYPE
};

// Whether the page asked to end the session: its Done button, Show now, after which the frame
// shows the picked photo before it sleeps, or a firmware update, after which it restarts into the
// new firmware.
struct FinishRequest
{
    enum enum_type
    {
        None,
        Requested,
        ShowPhoto,
        FirmwareUpdated,
    };

    ETL_DECLARE_ENUM_TYPE(FinishRequest, std::uint8_t)
    ETL_ENUM_TYPE(None, "None")
    ETL_ENUM_TYPE(Requested, "Requested")
    ETL_ENUM_TYPE(ShowPhoto, "ShowPhoto")
    ETL_ENUM_TYPE(FirmwareUpdated, "FirmwareUpdated")
    ETL_END_ENUM_TYPE
};

// Decides whether the portal session ends. Times are `millis()` values; the math stays correct
// across a `millis()` wrap. Any button action other than None ends the session, and so does any
// finish request from the page; a press wins over a finish request, both win over the hard cap,
// and the hard cap wins over idle.
[[nodiscard]] PortalExitReason portal_exit_reason(
    std::uint32_t now_milliseconds,
    std::uint32_t start_milliseconds,
    std::uint32_t last_activity_milliseconds,
    ButtonAction button,
    FinishRequest finish);

} // namespace memento
