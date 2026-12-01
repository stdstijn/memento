#include "button_manager.hpp"
#include "board_pins.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Button";

constexpr std::uint32_t debounce_milliseconds = 50;
constexpr std::uint32_t long_press_threshold_milliseconds = 2500;
constexpr std::uint32_t sample_interval_milliseconds = 10;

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

    const std::uint32_t press_start_milliseconds = millis();
    const etl::optional<std::uint32_t> release_start_milliseconds =
        wait_for_debounced_release(press_start_milliseconds, long_press_threshold_milliseconds);

    if (!release_start_milliseconds)
    {
        return long_press_threshold_milliseconds;
    }

    return *release_start_milliseconds - press_start_milliseconds;
}

bool ButtonManager::wait_for_release(std::uint32_t timeout_milliseconds)
{
    return wait_for_debounced_release(millis(), timeout_milliseconds).has_value();
}

ButtonAction ButtonManager::classify_press(std::uint32_t duration_milliseconds) const
{
    ButtonAction action = ButtonAction::Short;

    if (duration_milliseconds >= long_press_threshold_milliseconds)
    {
        action = ButtonAction::Long;
    }

    ESP_LOGI(tag, "pressed %u ms -> %s", duration_milliseconds, action.c_str());

    return action;
}

etl::optional<std::uint32_t> ButtonManager::wait_for_debounced_release(
    std::uint32_t start_milliseconds,
    std::uint32_t timeout_milliseconds) const
{
    std::uint32_t release_start_milliseconds = 0;

    bool release_pending = false;

    while (true)
    {
        const std::uint32_t now_milliseconds = millis();

        if (is_pressed())
        {
            if (now_milliseconds - start_milliseconds >= timeout_milliseconds)
            {
                return etl::nullopt;
            }

            // Any pending release is canceled because the button is pressed again.
            release_pending = false;
        }
        else if (!release_pending)
        {
            // Start timing a possible release.
            release_start_milliseconds = now_milliseconds;

            release_pending = true;
        }
        else if (now_milliseconds - release_start_milliseconds >= debounce_milliseconds)
        {
            // The release stayed stable long enough to count.
            return release_start_milliseconds;
        }

        delay(sample_interval_milliseconds);
    }
}

} // namespace memento
