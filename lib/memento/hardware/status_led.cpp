#include "status_led.hpp"

#include "board_pins.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Led";

constexpr std::uint32_t pwm_frequency_hertz = 5000;
constexpr std::uint8_t pwm_resolution_bits = 8;

constexpr std::uint64_t microseconds_per_millisecond = 1000;

// A breath's fade ends this long before the timer starts the next one, so the pin is free again.
constexpr std::uint32_t fade_margin_milliseconds = 100;

// esp_timer_stop does not wait for a callback already running on the other core. A breathe callback
// can block for a few milliseconds (ledcFadeWithInterruptArg waits for the start duty to latch), so
// this is only a short pause; wait_for_fade covers a callback still running, because the fade
// count is raised before that call.
constexpr std::uint32_t callback_settle_milliseconds = 2;

// Bounds the wait for fades to end, in case an end is never reported; no effect fades longer.
constexpr std::uint32_t longest_fade_milliseconds = 5000;
constexpr std::uint32_t fade_poll_milliseconds = 1;

constexpr etl::array led_pins{status_led_red_pin, status_led_green_pin, status_led_blue_pin};

etl::array<std::uint8_t, 3> levels_of(LedColor color)
{
    return {color.red, color.green, color.blue};
}

} // namespace

StatusLed::StatusLed()
    : timer(nullptr),
      initialized(false),
      repeat(Repeat::None),
      repeat_color(led_dark),
      half_period_milliseconds(0),
      lit(false),
      running_fades(0)
{
}

bool StatusLed::initialize()
{
    for (const gpio_num_t pin : led_pins)
    {
        if (!ledcAttach(pin, pwm_frequency_hertz, pwm_resolution_bits))
        {
            ESP_LOGE(tag, "cannot attach pin %d to LEDC", static_cast<int>(pin));
            return false;
        }
        ledcWrite(pin, 0);
    }

    esp_timer_create_args_t timer_arguments{};
    timer_arguments.callback = &StatusLed::on_half_period;
    timer_arguments.arg = this;
    timer_arguments.dispatch_method = ESP_TIMER_TASK;
    timer_arguments.name = "status_led";

    const esp_err_t result = esp_timer_create(&timer_arguments, &timer);
    if (result != ESP_OK)
    {
        ESP_LOGE(tag, "timer creation failed: %d", result);
        return false;
    }

    initialized = true;
    return true;
}

void StatusLed::show(LedColor color)
{
    if (!initialized)
    {
        return;
    }

    stop_repeat();
    wait_for_fade();
    write(color);
}

void StatusLed::fade_out(LedColor color, std::uint32_t fade_milliseconds)
{
    if (!initialized)
    {
        return;
    }

    stop_repeat();
    wait_for_fade();
    fade(color, led_dark, fade_milliseconds);
}

void StatusLed::breathe(LedColor color, std::uint32_t period_milliseconds)
{
    start_repeat(Repeat::Breathe, color, period_milliseconds);
}

void StatusLed::blink(LedColor color, std::uint32_t period_milliseconds)
{
    start_repeat(Repeat::Blink, color, period_milliseconds);
}

void StatusLed::sweep_and_wait(etl::span<const LedColor> colors, std::uint32_t step_milliseconds)
{
    if (!initialized)
    {
        return;
    }

    stop_repeat();
    wait_for_fade();

    // A pin runs one fade at a time, so each step waits for the one before it.
    for (std::size_t index = 1; index < colors.size(); ++index)
    {
        fade(colors[index - 1], colors[index], step_milliseconds);
        wait_for_fade();
    }
}

void StatusLed::turn_off()
{
    if (!initialized)
    {
        return;
    }

    stop_repeat();
    wait_for_fade();
    write(led_dark);

    // An input without pulls leaves the anode floating, so the LED cannot light in deep sleep.
    for (const gpio_num_t pin : led_pins)
    {
        ledcDetach(pin);
        pinMode(pin, INPUT);
    }

    initialized = false;
}

void StatusLed::on_half_period(void* argument)
{
    StatusLed& led = *static_cast<StatusLed*>(argument);
    led.lit = !led.lit;

    LedColor from = led.repeat_color;
    LedColor to = led_dark;
    if (led.lit)
    {
        from = led_dark;
        to = led.repeat_color;
    }

    if (led.repeat == Repeat::Breathe)
    {
        led.fade(from, to, led.half_period_milliseconds - fade_margin_milliseconds);
    }
    else
    {
        led.write(to);
    }
}

void StatusLed::start_repeat(Repeat new_repeat, LedColor color, std::uint32_t period_milliseconds)
{
    if (!initialized)
    {
        return;
    }

    stop_repeat();
    wait_for_fade();
    write(led_dark);

    repeat = new_repeat;
    repeat_color = color;
    half_period_milliseconds = period_milliseconds / 2;
    lit = false;

    // The first half lights at once, so the effect starts without a led_dark pause.
    on_half_period(this);

    const esp_err_t result = esp_timer_start_periodic(
        timer,
        static_cast<std::uint64_t>(half_period_milliseconds) * microseconds_per_millisecond);
    if (result != ESP_OK)
    {
        ESP_LOGE(tag, "timer start failed: %d", result);
    }
}

void StatusLed::stop_repeat()
{
    if (repeat == Repeat::None)
    {
        return;
    }

    // Fails harmlessly when the timer is not running.
    esp_timer_stop(timer);
    delay(callback_settle_milliseconds);
    repeat = Repeat::None;
}

void StatusLed::write(LedColor color)
{
    const etl::array levels = levels_of(color);

    for (std::size_t index = 0; index < led_pins.size(); ++index)
    {
        ledcWrite(led_pins[index], levels[index]);
    }
}

void StatusLed::fade(LedColor from, LedColor to, std::uint32_t fade_milliseconds)
{
    const etl::array from_levels = levels_of(from);
    const etl::array to_levels = levels_of(to);

    for (std::size_t index = 0; index < led_pins.size(); ++index)
    {
        if (from_levels[index] == to_levels[index])
        {
            ledcWrite(led_pins[index], to_levels[index]);
            continue;
        }

        ++running_fades;
        if (!ledcFadeWithInterruptArg(
                led_pins[index],
                from_levels[index],
                to_levels[index],
                static_cast<int>(fade_milliseconds),
                &StatusLed::on_fade_end,
                this))
        {
            --running_fades;
            ESP_LOGW(tag, "fade on pin %d failed", static_cast<int>(led_pins[index]));
        }
    }
}

// Called from the fade-end interrupt, after the core has freed the pin for the next fade.
void IRAM_ATTR StatusLed::on_fade_end(void* argument)
{
    --static_cast<StatusLed*>(argument)->running_fades;
}

void StatusLed::wait_for_fade()
{
    const std::uint32_t start_milliseconds = millis();

    while (running_fades > 0)
    {
        if (millis() - start_milliseconds > longest_fade_milliseconds)
        {
            ESP_LOGW(tag, "fade end not reported; continuing");
            running_fades = 0;
            return;
        }

        delay(fade_poll_milliseconds);
    }
}

} // namespace memento
