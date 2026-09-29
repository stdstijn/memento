#pragma once

#include <cstdint>
#include <string>

namespace memento
{

inline constexpr std::uint32_t default_interval_seconds = 6 * 60 * 60;

struct FrameState
{
    std::string current_image_id;

    std::uint32_t interval_seconds = default_interval_seconds;
    std::uint32_t sequence_number = 0;

    bool low_battery_hold = false;
};

enum class WakeReason
{
    PowerOn,
    Timer,
    Button,
    WatchdogReset,
    Unknown,
};

enum class ApplicationMode
{
    Cycle,
    Portal,
    SleepOnly,
};

enum class ButtonAction
{
    Short,
    Long,
    None,
};

[[nodiscard]] inline const char* to_string(WakeReason reason)
{
    switch (reason)
    {
        case WakeReason::PowerOn:
            return "PowerOn";
        case WakeReason::Timer:
            return "Timer";
        case WakeReason::Button:
            return "Button";
        case WakeReason::WatchdogReset:
            return "WatchdogReset";
        case WakeReason::Unknown:
            return "Unknown";
    }

    return "Invalid";
}

[[nodiscard]] inline const char* to_string(ApplicationMode mode)
{
    switch (mode)
    {
        case ApplicationMode::Cycle:
            return "Cycle";
        case ApplicationMode::Portal:
            return "Portal";
        case ApplicationMode::SleepOnly:
            return "SleepOnly";
    }

    return "Invalid";
}

[[nodiscard]] inline const char* to_string(ButtonAction action)
{
    switch (action)
    {
        case ButtonAction::Short:
            return "Short";
        case ButtonAction::Long:
            return "Long";
        case ButtonAction::None:
            return "None";
    }

    return "Invalid";
}

} // namespace memento
