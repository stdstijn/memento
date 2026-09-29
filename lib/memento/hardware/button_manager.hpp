#pragma once

#include "memento_types.hpp"

#include <cstdint>

namespace memento
{

class ButtonManager
{
public:
    ButtonManager();

    void initialize();

    // Returns true if button is currently pressed
    [[nodiscard]] bool is_pressed() const;

    // Measures the observed press until a debounced release or the long-press threshold.
    [[nodiscard]] std::uint32_t sample_press_duration();

    // Called for a confirmed button wake; even zero observed time is a short press.
    [[nodiscard]] ButtonAction classify_press(std::uint32_t duration_miliseconds) const;
};

} // namespace memento
