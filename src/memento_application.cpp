#include "memento_application.hpp"

#include "battery_monitor.hpp"
#include "button_manager.hpp"
#include "captive_portal.hpp"
#include "image_manager.hpp"
#include "inkplate_display.hpp"
#include "power_manager.hpp"
#include "rtc_manager.hpp"
#include "sd_card_manager.hpp"
#include "state_store.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "App";

#ifdef MEMENTO_HARDWARE_POC
constexpr std::uint32_t diagnostic_interval_seconds = 60;
constexpr std::uint32_t diagnostic_watchdog_timeout_miliseconds = 120000;
#endif

} // namespace

MementoApplication::MementoApplication(
    InkplateDisplay& display,
    SDCardManager& sd_card_manager,
    PowerManager& power_manager,
    ButtonManager& button_manager,
    RTCManager& rtc_clock,
    StateStore& state_store,
    ImageManager& image_manager,
    CaptivePortal& captive_portal,
    BatteryMonitor& battery_monitor)
    : display(display),
      sd_card_manager(sd_card_manager),
      power_manager(power_manager),
      button_manager(button_manager),
      rtc_clock(rtc_clock),
      state_store(state_store),
      image_manager(image_manager),
      captive_portal(captive_portal),
      battery_monitor(battery_monitor),
      wake_reason(WakeReason::Unknown),
      button_action(ButtonAction::None),
      application_mode(ApplicationMode::SleepOnly)
{
}

void MementoApplication::setup()
{
    button_manager.initialize();

    wake_reason = power_manager.get_wake_reason();

    if (wake_reason == WakeReason::Button)
    {
        button_action = button_manager.classify_press(button_manager.sample_press_duration());
    }

    ESP_LOGI(tag, "wake reason %s", wake_reason.c_str());

    display.initialize();

    if (!sd_card_manager.initialize())
    {
        ESP_LOGE(tag, "SD card unavailable; persistence and images will not work");
    }
}

void MementoApplication::run()
{
#ifdef MEMENTO_HARDWARE_POC
    run_hardware_diagnostics();
    go_to_sleep(diagnostic_interval_seconds);
#endif

    application_mode = decide_mode();

    ESP_LOGI(tag, "running mode %s", application_mode.c_str());

    switch (application_mode)
    {
        case ApplicationMode::Cycle:
        {
            run_cycle();
            break;
        }
        case ApplicationMode::Portal:
        {
            run_portal();
            break;
        }
        case ApplicationMode::SleepOnly:
        {
            break;
        }
    }

    go_to_sleep(default_interval_seconds);
}

ApplicationMode MementoApplication::decide_mode()
{
    switch (wake_reason)
    {
        case WakeReason::Timer:
        {
            // TODO: A low-battery hold may turn this into a recheck-only wake.
            return ApplicationMode::Cycle;
        }
        case WakeReason::Button:
        {
            if (button_action == ButtonAction::Long)
            {
                return ApplicationMode::Portal;
            }
            else
            {
                return ApplicationMode::Cycle;
            }
        }
        case WakeReason::WatchdogReset:
        {
            ESP_LOGW(tag, "recovered from watchdog reset; skipping cycle");
            return ApplicationMode::SleepOnly;
        }
        case WakeReason::PowerOn:
        case WakeReason::Unknown:
        {
            return ApplicationMode::SleepOnly;
        }
    }

    return ApplicationMode::SleepOnly;
}

void MementoApplication::run_cycle()
{
    ESP_LOGD(tag, "cycle start");

    // TODO:
    // 1. Arm watchdog.
    // 2. Read battery state and apply low-battery hysteresis.
    // 3. Load persisted state.
    // 4. Select and display the next image.
    // 5. Save updated state.
    // 6. Arm the next timer interval.
    // 7. Disarm watchdog.
}

void MementoApplication::run_portal()
{
    ESP_LOGD(tag, "portal start");

    // TODO:
    // 1. Set an independent portal deadline before enabling Wi-Fi.
    // 2. Start the captive portal.
    // 3. Run until inactive or the hard deadline is reached.
    // 4. Stop the captive portal.
    // 5. Arm the next cycle timer.
}

void MementoApplication::run_hardware_diagnostics()
{
#ifdef MEMENTO_HARDWARE_POC
    ESP_LOGI(tag, "hardware POC; wake=%s", wake_reason.c_str());

    if (wake_reason == WakeReason::Button)
    {
        ESP_LOGI(tag, "button action=%s (duration after boot only)", button_action.c_str());
    }

    const std::uint32_t voltage_mv = battery_monitor.read_voltage_mv();
    ESP_LOGI(tag, "battery=%u mV (percentage not calibrated)", voltage_mv);

    if (rtc_clock.is_set())
    {
        ESP_LOGI(tag, "external RTC epoch=%u (not used for interval wake)", rtc_clock.get_epoch());
    }
    else
    {
        ESP_LOGW(tag, "external RTC unset; portal time sync deferred");
    }

    if (sd_card_manager.is_initialized())
    {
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

    if (wake_reason == WakeReason::PowerOn || wake_reason == WakeReason::Button)
    {
        if (power_manager.arm_watchdog(diagnostic_watchdog_timeout_miliseconds))
        {
            display.show_diagnostic_pattern();
            if (!power_manager.disarm_watchdog())
            {
                ESP_LOGE(tag, "watchdog remained active");
            }
        }
        else
        {
            ESP_LOGW(tag, "display refresh without dedicated task watchdog");
            display.show_diagnostic_pattern();
        }
    }
#endif
}

[[noreturn]] void MementoApplication::go_to_sleep(std::uint32_t interval_seconds)
{
    sd_card_manager.sleep();

    const bool button_released = !button_manager.is_pressed();
    const bool configured = power_manager.configure_wake_sources(interval_seconds, button_released);

    if (!configured)
    {
        ESP_LOGE(tag, "wake configuration failed; entering sleep with available sources");
    }

    ESP_LOGI(tag, "entering deep sleep; requested timer interval=%u s", interval_seconds);

    power_manager.enter_deep_sleep();
}

} // namespace memento
