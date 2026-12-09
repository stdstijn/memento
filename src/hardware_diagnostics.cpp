// Hardware bring-up firmware (env memento_poc): checks the board peripherals once per wake and
// sleeps for a minute. It is a separate program, so it is not a mode of the application.

#include "battery_monitor.hpp"
#include "button_manager.hpp"
#include "inkplate_display.hpp"
#include "power_manager.hpp"
#include "rtc_manager.hpp"
#include "sd_card_manager.hpp"
#include "status_led.hpp"

#include <Arduino.h>
#include <Inkplate.h>
#include <etl/array.h>
#include <etl/error_handler.h>

#include <cstdint>

namespace
{

constexpr char tag[] = "POC";

constexpr unsigned long serial_baud = 115200;

constexpr std::uint32_t diagnostic_interval_seconds = 60;
constexpr std::uint32_t diagnostic_watchdog_timeout_milliseconds = 120000;

// The bring-up only logs how long the button was held; the application decides what that means.
constexpr std::uint32_t press_sample_limit_milliseconds = 5000;

Inkplate inkplate;

memento::SDCardManager sd_card_manager(inkplate);
memento::InkplateDisplay display(inkplate);
memento::PowerManager power_manager;
memento::ButtonManager button_manager;
memento::RTCManager rtc_clock(inkplate);
memento::BatteryMonitor battery_monitor(inkplate);
memento::StatusLed status_led;

// Copies of the application's LED colors and timings (private to the application, which this
// firmware may not use), so they can be judged on the board. Keep them in step by hand.
struct NamedLedColor
{
    const char* name;
    memento::LedColor color;
};

constexpr memento::LedColor held_color{48, 48, 48};
constexpr memento::LedColor short_press_color{0, 64, 0};
constexpr memento::LedColor long_press_color{0, 0, 64};
constexpr memento::LedColor hold_color{64, 24, 0};
constexpr memento::LedColor portal_color{0, 0, 64};
constexpr memento::LedColor problem_color{64, 0, 0};

constexpr etl::array steady_led_colors{
    NamedLedColor{"held (button down)", held_color},
    NamedLedColor{"short press", short_press_color},
    NamedLedColor{"long press", long_press_color},
    NamedLedColor{"hold", hold_color},
    NamedLedColor{"portal", portal_color},
    NamedLedColor{"problem / update failed", problem_color},
    NamedLedColor{"rainbow red", {64, 0, 0}},
    NamedLedColor{"rainbow yellow", {48, 48, 0}},
    NamedLedColor{"rainbow green", {0, 64, 0}},
    NamedLedColor{"rainbow cyan", {0, 48, 48}},
    NamedLedColor{"rainbow blue", {0, 0, 64}},
    NamedLedColor{"rainbow purple", {48, 0, 64}},
};

constexpr etl::array power_on_rainbow{
    memento::led_dark,
    memento::LedColor{64, 0, 0},
    memento::LedColor{48, 48, 0},
    memento::LedColor{0, 64, 0},
    memento::LedColor{0, 48, 48},
    memento::LedColor{0, 0, 64},
    memento::LedColor{48, 0, 64},
    memento::led_dark,
};

constexpr std::uint32_t steady_color_milliseconds = 3000;
constexpr std::uint32_t pause_milliseconds = 1000;
constexpr std::uint32_t power_on_step_milliseconds = 250;
constexpr std::uint32_t short_press_fade_milliseconds = 1000;
constexpr std::uint32_t hold_fade_milliseconds = 2000;
constexpr std::uint32_t portal_breath_milliseconds = 4000;
constexpr std::uint32_t problem_blink_milliseconds = 1000;
constexpr std::uint32_t update_failed_blink_milliseconds = 250;
constexpr std::uint32_t effect_milliseconds = 8000;

void log_etl_error(const etl::exception& error)
{
    ESP_LOGE(
        "ETL",
        "%s (%s:%d)",
        error.what(),
        error.file_name(),
        static_cast<int>(error.line_number()));
}

void log_wake(memento::WakeReason wake_reason)
{
    ESP_LOGI(tag, "hardware POC; wake=%s", wake_reason.c_str());

    if (wake_reason == memento::WakeReason::Button)
    {
        const std::uint32_t held_milliseconds =
            button_manager.sample_press_duration(press_sample_limit_milliseconds);

        ESP_LOGI(tag, "button held %u ms (after boot only)", held_milliseconds);
    }
}

void log_battery_and_clock()
{
    const std::uint32_t voltage_mv = battery_monitor.read_voltage_mv();
    ESP_LOGI(tag, "battery=%u mV", voltage_mv);

    if (rtc_clock.is_set())
    {
        ESP_LOGI(tag, "external RTC epoch=%u", rtc_clock.get_epoch());
    }
    else
    {
        ESP_LOGW(tag, "external RTC unset");
    }
}

void log_sd_root()
{
    if (!sd_card_manager.initialize())
    {
        ESP_LOGE(tag, "SD card unavailable");
        return;
    }

    FsFile root = sd_card_manager.get_filesystem().open("/");

    if (!root || !root.isDirectory())
    {
        ESP_LOGW(tag, "SD mounted but root directory cannot be read");
    }
    else
    {
        ESP_LOGI(tag, "SD root directory readable");
    }

    root.close();
}

void log_led_step(const char* name, memento::LedColor color)
{
    ESP_LOGI(tag, "LED %s rgb=(%u, %u, %u)", name, color.red, color.green, color.blue);
}

void pause_dark()
{
    status_led.show(memento::led_dark);
    delay(pause_milliseconds);
}

// Every color and effect the application uses, each named in the log, about 70 s in all.
void show_led_colors()
{
    if (!status_led.initialize())
    {
        ESP_LOGE(tag, "status LED unavailable");
        return;
    }

    for (const NamedLedColor& entry : steady_led_colors)
    {
        log_led_step(entry.name, entry.color);
        status_led.show(entry.color);
        delay(steady_color_milliseconds);
        pause_dark();
    }

    ESP_LOGI(tag, "LED power-on rainbow sweep");
    status_led.sweep_and_wait(power_on_rainbow, power_on_step_milliseconds);
    pause_dark();

    log_led_step("short press fade-out", short_press_color);
    status_led.fade_out(short_press_color, short_press_fade_milliseconds);
    delay(short_press_fade_milliseconds);
    pause_dark();

    log_led_step("hold fade-out", hold_color);
    status_led.fade_out(hold_color, hold_fade_milliseconds);
    delay(hold_fade_milliseconds);
    pause_dark();

    log_led_step("portal breathe", portal_color);
    status_led.breathe(portal_color, portal_breath_milliseconds);
    delay(effect_milliseconds);
    pause_dark();

    log_led_step("problem blink", problem_color);
    status_led.blink(problem_color, problem_blink_milliseconds);
    delay(effect_milliseconds);
    pause_dark();

    log_led_step("update failed blink", problem_color);
    status_led.blink(problem_color, update_failed_blink_milliseconds);
    delay(effect_milliseconds);

    status_led.turn_off();
    ESP_LOGI(tag, "LED colors done");
}

void show_pattern_under_watchdog()
{
    // A panel refresh takes about 30 s; the watchdog catches a refresh that never returns.
    if (!power_manager.arm_watchdog(diagnostic_watchdog_timeout_milliseconds))
    {
        ESP_LOGW(tag, "display refresh without dedicated task watchdog");
        display.show_diagnostic_pattern();
        return;
    }

    display.show_diagnostic_pattern();
}

[[noreturn]] void go_to_sleep()
{
    sd_card_manager.sleep();

    memento::ButtonWake button_wake = memento::ButtonWake::Armed;

    if (button_manager.is_pressed())
    {
        button_wake = memento::ButtonWake::TimerOnly;
    }

    if (!power_manager.configure_wake_sources(diagnostic_interval_seconds, button_wake))
    {
        ESP_LOGE(tag, "wake configuration failed; entering sleep with available sources");
    }

    ESP_LOGI(
        tag,
        "entering deep sleep; requested timer interval=%u s",
        diagnostic_interval_seconds);

    power_manager.enter_deep_sleep();
}

} // namespace

// Never confirms a firmware installed through the portal, so this build, sent there by mistake, is
// rolled back at the next power-on or reset: it has no portal to replace it with. Not after a
// timer wake: the bootloader skips the check on wakes from deep sleep. Flashed over USB it is not
// pending and keeps running. C linkage: the framework's weak default is C.
extern "C" bool verifyRollbackLater()
{
    return true;
}

void setup()
{
    Serial.begin(serial_baud);

    etl::error_handler::set_callback<log_etl_error>();

    button_manager.initialize();

    const memento::WakeReason wake_reason = power_manager.get_wake_reason();
    log_wake(wake_reason);

    if (!display.initialize())
    {
        ESP_LOGE(tag, "display unavailable");
    }

    log_battery_and_clock();
    log_sd_root();

    if (wake_reason == memento::WakeReason::PowerOn || wake_reason == memento::WakeReason::Button)
    {
        show_led_colors();
        show_pattern_under_watchdog();
    }

    go_to_sleep();
}

void loop()
{
    // setup() always ends in deep sleep.
}
