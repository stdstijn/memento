#include "wake_policy.hpp"

namespace memento
{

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

} // namespace memento
