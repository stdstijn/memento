#pragma once

#include <esp_timer.h>
#include <etl/array.h>
#include <etl/span.h>

#include <atomic>
#include <cstdint>

namespace memento
{

// Channel levels, 0 (dark) to 255 (full duty).
struct LedColor
{
    std::uint8_t red;
    std::uint8_t green;
    std::uint8_t blue;
};

inline constexpr LedColor led_dark{0, 0, 0};

// The common-cathode RGB LED in the case. LEDC holds each duty and runs every fade in hardware; a
// timer only turns a breath around or toggles a blink, so effects keep going while the main loop
// blocks on a panel refresh.
class StatusLed
{
public:
    StatusLed();

    // Attaches the pins to LEDC. Returns false when that fails; the LED then stays dark.
    [[nodiscard]] bool initialize();

    void show(LedColor color);
    void fade_out(LedColor color, std::uint32_t fade_milliseconds);
    void breathe(LedColor color, std::uint32_t period_milliseconds);
    void blink(LedColor color, std::uint32_t period_milliseconds);

    // Fades from each colour to the next, one step of `step_milliseconds` each.
    void sweep_and_wait(etl::span<const LedColor> colors, std::uint32_t step_milliseconds);

    // Darkens the LED and releases its pins, so it draws nothing in deep sleep. The ESP32 cannot
    // stop a running fade, so this first waits until LEDC reports its end.
    void turn_off();

private:
    enum class Repeat : std::uint8_t
    {
        None,
        Breathe,
        Blink,
    };

    static void on_half_period(void* argument);
    static void on_fade_end(void* argument);

    void start_repeat(Repeat repeat, LedColor color, std::uint32_t period_milliseconds);
    void stop_repeat();
    void write(LedColor color);
    void fade(LedColor from, LedColor to, std::uint32_t fade_milliseconds);
    void wait_for_fade();

    esp_timer_handle_t timer;
    bool initialized;
    Repeat repeat;
    LedColor repeat_color;
    std::uint32_t half_period_milliseconds;
    bool lit;
    // Channels whose fade has not reported its end yet.
    std::atomic<std::uint32_t> running_fades;
};

} // namespace memento
