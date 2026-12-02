// Hardware bring-up firmware (env memento_poc): checks the board peripherals once per wake and
// sleeps for a minute. It is a separate program, so it is not a mode of the application.

#include "battery_monitor.hpp"
#include "button_manager.hpp"
#include "inkplate_display.hpp"
#include "power_manager.hpp"
#include "rtc_manager.hpp"
#include "sd_card_manager.hpp"

#include <Arduino.h>
#include <Inkplate.h>
#include <etl/error_handler.h>

#include <cstdint>

namespace
{

constexpr char tag[] = "POC";

constexpr unsigned long serial_baud = 115200;

constexpr std::uint32_t diagnostic_interval_seconds = 60;
constexpr std::uint32_t diagnostic_watchdog_timeout_milliseconds = 120000;

Inkplate inkplate;

memento::SDCardManager sd_card_manager(inkplate);
memento::InkplateDisplay display(inkplate);
memento::PowerManager power_manager;
memento::ButtonManager button_manager;
memento::RTCManager rtc_clock(inkplate);
memento::BatteryMonitor battery_monitor(inkplate);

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
        const memento::ButtonAction button_action =
            button_manager.classify_press(button_manager.sample_press_duration());

        ESP_LOGI(tag, "button action=%s (duration after boot only)", button_action.c_str());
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
        show_pattern_under_watchdog();
    }

    go_to_sleep();
}

void loop()
{
    // setup() always ends in deep sleep.
}
