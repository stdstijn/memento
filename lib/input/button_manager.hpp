#pragma once

#include "memento_types.hpp"

#include <cstdint>

namespace memento
{

class ButtonManager
{
public:
    ButtonManager();

    // Returns true if button is currently pressed
    [[nodiscard]] bool is_pressed() const;

    // Samples button press duration over a window
    // Returns duration in milliseconds
    [[nodiscard]] std::uint32_t sample_press_duration(std::uint32_t window_ms);

    // Classifies a press duration into an action
    [[nodiscard]] ButtonAction classify_press(std::uint32_t duration_ms) const;

private:
    static constexpr std::uint32_t SHORT_PRESS_THRESHOLD_MS = 500;
    static constexpr std::uint32_t LONG_PRESS_THRESHOLD_MS = 3000;
};

} // namespace memento
