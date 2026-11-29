#include "wake_policy.hpp"

namespace memento
{

namespace
{

constexpr std::uint8_t hold_enter_percent = 15;
constexpr std::uint8_t hold_leave_percent = 30;

} // namespace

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
            if (button == ButtonAction::Long)
            {
                return ApplicationMode::Portal;
            }
            else
            {
                return ApplicationMode::Cycle;
            }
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
