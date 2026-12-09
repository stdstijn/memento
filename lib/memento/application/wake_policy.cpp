#include "wake_policy.hpp"

namespace memento
{

namespace
{

constexpr std::uint8_t hold_enter_percent = 15;
constexpr std::uint8_t hold_leave_percent = 30;

constexpr std::uint32_t shortest_remaining_sleep_seconds = 60;
// The longest interval is 24 h, and quiet hours stretch a sleep by less than a day.
constexpr std::uint32_t longest_planned_sleep_seconds = 2 * 24 * 60 * 60;

ApplicationMode mode_for_button(ButtonAction button)
{
    switch (button)
    {
        case ButtonAction::Tap:
        {
            // A tap only shows that the frame is on.
            return ApplicationMode::SleepOnly;
        }
        case ButtonAction::Short:
        {
            return ApplicationMode::Cycle;
        }
        case ButtonAction::Long:
        {
            return ApplicationMode::Portal;
        }
        case ButtonAction::None:
        default:
        {
            // A button wake without a sample still cycles, as before.
            return ApplicationMode::Cycle;
        }
    }
}

} // namespace

ButtonAction button_action_for(std::uint32_t held_milliseconds)
{
    if (held_milliseconds < short_press_milliseconds)
    {
        return ButtonAction::Tap;
    }

    if (held_milliseconds < long_press_milliseconds)
    {
        return ButtonAction::Short;
    }

    return ButtonAction::Long;
}

ApplicationMode mode_for_wake(WakeReason reason, ButtonAction button)
{
    switch (reason)
    {
        case WakeReason::Timer:
        {
            return ApplicationMode::Cycle;
        }
        case WakeReason::Button:
        {
            return mode_for_button(button);
        }
        case WakeReason::PowerOn:
        case WakeReason::WatchdogReset:
        case WakeReason::Unknown:
        default:
        {
            return ApplicationMode::SleepOnly;
        }
    }
}

std::uint32_t remaining_sleep_seconds(etl::optional<std::uint32_t> seconds_until_planned_wake)
{
    if (!seconds_until_planned_wake.has_value())
    {
        return default_interval_seconds;
    }

    if (seconds_until_planned_wake.value() > longest_planned_sleep_seconds)
    {
        return default_interval_seconds;
    }

    if (seconds_until_planned_wake.value() < shortest_remaining_sleep_seconds)
    {
        return shortest_remaining_sleep_seconds;
    }

    return seconds_until_planned_wake.value();
}

bool reads_saved_interval(WakeReason reason)
{
    return reason == WakeReason::PowerOn;
}

BatteryHold battery_hold_after(BatteryHold current, etl::optional<std::uint8_t> battery_percent)
{
    if (!battery_percent.has_value())
    {
        return BatteryHold::Off;
    }

    if (current == BatteryHold::On)
    {
        if (battery_percent.value() >= hold_leave_percent)
        {
            return BatteryHold::Off;
        }
        return BatteryHold::On;
    }

    if (battery_percent.value() <= hold_enter_percent)
    {
        return BatteryHold::On;
    }
    return BatteryHold::Off;
}

} // namespace memento
