#include "button_manager.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Button";

} // namespace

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
    ButtonAction action = ButtonAction::Long;

    if (duration_ms < SHORT_PRESS_THRESHOLD_MS)
    {
        action = ButtonAction::None;
    }
    else if (duration_ms < LONG_PRESS_THRESHOLD_MS)
    {
        action = ButtonAction::Short;
    }

    ESP_LOGD(tag, "pressed %u ms -> %s", duration_ms, to_string(action));
    return action;
}

} // namespace memento
