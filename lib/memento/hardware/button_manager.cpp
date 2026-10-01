#include "button_manager.hpp"
#include "board_pins.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Button";

constexpr std::uint32_t debounce_miliseconds = 50;
constexpr std::uint32_t long_press_threshold_miliseconds = 5000;
constexpr std::uint32_t sample_interval_miliseconds = 10;

} // namespace

ButtonManager::ButtonManager() = default;

void ButtonManager::initialize()
{
    pinMode(wake_button_pin, INPUT);

    ESP_LOGD(tag, "wake button GPIO%u initialized", wake_button_pin);
}

bool ButtonManager::is_pressed() const
{
    return digitalRead(wake_button_pin) == LOW;
}

std::uint32_t ButtonManager::sample_press_duration()
{
    if (!is_pressed())
    {
        return 0;
    }

    const std::uint32_t press_start_miliseconds = millis();
    std::uint32_t release_start_miliseconds = 0;

    bool release_pending = false;

    while (true)
    {
        const std::uint32_t now_miliseconds = millis();

        if (is_pressed())
        {
            if (now_miliseconds - press_start_miliseconds >= long_press_threshold_miliseconds)
            {
                return long_press_threshold_miliseconds;
            }

            // Any pending release is canceled because the button is pressed again.
            release_pending = false;
        }
        else if (!release_pending)
        {
            // Start timing a possible release.
            release_start_miliseconds = now_miliseconds;

            release_pending = true;
        }
        else if (now_miliseconds - release_start_miliseconds >= debounce_miliseconds)
        {
            // The release stayed stable long enough to count.
            return release_start_miliseconds - press_start_miliseconds;
        }

        delay(sample_interval_miliseconds);
    }
}

ButtonAction ButtonManager::classify_press(std::uint32_t duration_miliseconds) const
{
    ButtonAction action = ButtonAction::Short;

    if (duration_miliseconds >= long_press_threshold_miliseconds)
    {
        action = ButtonAction::Long;
    }

    ESP_LOGD(tag, "pressed %u ms -> %s", duration_miliseconds, action.c_str());

    return action;
}

} // namespace memento
