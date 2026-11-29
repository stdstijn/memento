#pragma once

#include <cstdint>

namespace memento
{

// What the status LED shows. The application picks the pattern; a driver turns the colour into
// PWM duty. Timer wakes use Off so a decorative photo change stays dark.
enum class LedPattern : std::uint8_t
{
    Off,
    Problem,
    Portal,
    ButtonHeld,
    LongPressReached,
    ShortPress,
};

// Channel levels, 0 (dark) to 255 (full duty).
struct LedColor
{
    std::uint8_t red;
    std::uint8_t green;
    std::uint8_t blue;
};

[[nodiscard]] bool operator==(const LedColor& left, const LedColor& right);

// The colour at elapsed_ms since the pattern started. Repeating patterns repeat forever; the
// short-press fade stays dark once it has ended.
[[nodiscard]] LedColor led_color(LedPattern pattern, std::uint32_t elapsed_ms);

} // namespace memento
