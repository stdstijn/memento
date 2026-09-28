#include "button_manager.hpp"

namespace memento
{

ButtonManager::ButtonManager()
{
}

bool ButtonManager::is_pressed() const
{
    // TODO: Read GPIO pin status
    return false;
}

std::uint32_t ButtonManager::sample_press_duration(std::uint32_t window_ms)
{
    // TODO: Sample button state over time window
    // Return total press duration in ms
    return 0;
}

ButtonAction ButtonManager::classify_press(std::uint32_t duration_ms) const
{
    if (duration_ms < SHORT_PRESS_THRESHOLD_MS)
    {
        return ButtonAction::None;
    }
    if (duration_ms < LONG_PRESS_THRESHOLD_MS)
    {
        return ButtonAction::Short;
    }
    return ButtonAction::Long;
}

} // namespace memento
