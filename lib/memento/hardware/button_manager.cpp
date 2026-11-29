#include "button_manager.hpp"
#include "board_pins.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Button";

constexpr std::uint32_t debounce_miliseconds = 50;
constexpr std::uint32_t long_press_threshold_miliseconds = 2500;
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
    const etl::optional<std::uint32_t> release_start_miliseconds =
        wait_for_debounced_release(press_start_miliseconds, long_press_threshold_miliseconds);

    if (!release_start_miliseconds)
    {
        return long_press_threshold_miliseconds;
    }

    return *release_start_miliseconds - press_start_miliseconds;
}

bool ButtonManager::wait_for_release(std::uint32_t timeout_miliseconds)
{
    return wait_for_debounced_release(millis(), timeout_miliseconds).has_value();
}

ButtonAction ButtonManager::classify_press(std::uint32_t duration_miliseconds) const
{
    ButtonAction action = ButtonAction::Short;

    if (duration_miliseconds >= long_press_threshold_miliseconds)
    {
        action = ButtonAction::Long;
    }

    ESP_LOGI(tag, "pressed %u ms -> %s", duration_miliseconds, action.c_str());

    return action;
}

etl::optional<std::uint32_t> ButtonManager::wait_for_debounced_release(
    std::uint32_t start_miliseconds,
    std::uint32_t timeout_miliseconds) const
{
    std::uint32_t release_start_miliseconds = 0;

    bool release_pending = false;

    while (true)
    {
        const std::uint32_t now_miliseconds = millis();

        if (is_pressed())
        {
            if (now_miliseconds - start_miliseconds >= timeout_miliseconds)
            {
                return etl::nullopt;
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
            return release_start_miliseconds;
        }

        delay(sample_interval_miliseconds);
    }
}

} // namespace memento
