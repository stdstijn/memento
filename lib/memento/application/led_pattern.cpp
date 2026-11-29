#include "led_pattern.hpp"

namespace memento
{

namespace
{

// Colours are not settled: blue and green may be dim at 3.3 V until the LED is tested, so keep
// every colour here. Levels stay low because the light sits next to a photo.
constexpr LedColor dark{0, 0, 0};
constexpr LedColor problem_color{64, 0, 0};
constexpr LedColor portal_color{0, 0, 64};
constexpr LedColor held_color{48, 48, 48};
constexpr LedColor long_press_color{0, 0, 64};
constexpr LedColor short_press_color{0, 64, 0};

constexpr std::uint32_t problem_blink_period_ms = 1000;
constexpr std::uint32_t problem_blink_on_ms = 500;
constexpr std::uint32_t portal_breath_period_ms = 4000;
constexpr std::uint32_t short_press_fade_ms = 1000;

constexpr std::uint32_t full_intensity = 255;

LedColor scaled(LedColor color, std::uint32_t intensity)
{
    return LedColor{
        static_cast<std::uint8_t>(color.red * intensity / full_intensity),
        static_cast<std::uint8_t>(color.green * intensity / full_intensity),
        static_cast<std::uint8_t>(color.blue * intensity / full_intensity),
    };
}

// On for the first part of each period, so a problem lights at once.
LedColor blink(LedColor color, std::uint32_t elapsed_ms)
{
    if (elapsed_ms % problem_blink_period_ms < problem_blink_on_ms)
    {
        return color;
    }
    return dark;
}

// Rises from dark to full over half a period, then falls back.
LedColor breathe(LedColor color, std::uint32_t elapsed_ms)
{
    const std::uint32_t half_period_ms = portal_breath_period_ms / 2;
    const std::uint32_t phase_ms = elapsed_ms % portal_breath_period_ms;

    if (phase_ms < half_period_ms)
    {
        return scaled(color, phase_ms * full_intensity / half_period_ms);
    }
    return scaled(color, (portal_breath_period_ms - phase_ms) * full_intensity / half_period_ms);
}

// Starts at full and fades to dark once.
LedColor fade_out(LedColor color, std::uint32_t elapsed_ms)
{
    if (elapsed_ms >= short_press_fade_ms)
    {
        return dark;
    }
    return scaled(color, (short_press_fade_ms - elapsed_ms) * full_intensity / short_press_fade_ms);
}

} // namespace

bool operator==(const LedColor& left, const LedColor& right)
{
    return left.red == right.red && left.green == right.green && left.blue == right.blue;
}

LedColor led_color(LedPattern pattern, std::uint32_t elapsed_ms)
{
    switch (pattern)
    {
        case LedPattern::Problem:
        {
            return blink(problem_color, elapsed_ms);
        }
        case LedPattern::Portal:
        {
            return breathe(portal_color, elapsed_ms);
        }
        case LedPattern::ButtonHeld:
        {
            return held_color;
        }
        case LedPattern::LongPressReached:
        {
            return long_press_color;
        }
        case LedPattern::ShortPress:
        {
            return fade_out(short_press_color, elapsed_ms);
        }
        case LedPattern::Off:
        default:
        {
            return dark;
        }
    }
}

} // namespace memento
