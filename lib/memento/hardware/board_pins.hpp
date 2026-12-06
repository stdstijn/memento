#pragma once

#include <driver/gpio.h>

namespace memento
{

inline constexpr gpio_num_t wake_button_pin = GPIO_NUM_36;

// The status LED's anodes on the bottom-edge pads: free on this board, not strapping pins.
inline constexpr gpio_num_t status_led_red_pin = GPIO_NUM_26;
inline constexpr gpio_num_t status_led_green_pin = GPIO_NUM_25;
inline constexpr gpio_num_t status_led_blue_pin = GPIO_NUM_4;

} // namespace memento
