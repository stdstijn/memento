#include "memento_application.hpp"

#include "battery_monitor.hpp"
#include "button_manager.hpp"
#include "captive_portal.hpp"
#include "image_manager.hpp"
#include "inkplate_display.hpp"
#include "power_manager.hpp"
#include "rtc_clock.hpp"
#include "sd_card_manager.hpp"
#include "state_store.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "App";

constexpr std::uint32_t default_interval_seconds = 6 * 3600;
constexpr std::uint32_t low_battery_recheck_seconds = 45 * 60;
constexpr std::uint32_t portal_hard_deadline_seconds = 40 * 60;

} // namespace

MementoApplication::MementoApplication(
    InkplateDisplay& display,
    SDCardManager& sd_card_manager,
    PowerManager& power_manager,
    ButtonManager& button_manager,
    RtcClock& rtc_clock,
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
      application_mode(ApplicationMode::SleepOnly)
{
}

void MementoApplication::setup()
{
    display.initialize();

    if (!sd_card_manager.initialize())
    {
        ESP_LOGE(tag, "SD card unavailable; persistence and images will not work");
    }

    power_manager.configure_ext_wake_sources();
    wake_reason = power_manager.get_wake_reason();

    ESP_LOGI(tag, "wake reason %s", to_string(wake_reason));
}

void MementoApplication::run()
{
    application_mode = decide_mode();

    ESP_LOGI(tag, "running mode %s", to_string(application_mode));

    switch (application_mode)
    {
        case ApplicationMode::Cycle:
            run_cycle();
            break;

        case ApplicationMode::Portal:
            run_portal();
            break;

        case ApplicationMode::SleepOnly:
            // Leave the existing alarm schedule intact.
            break;
    }

    go_to_sleep(0);
}

ApplicationMode MementoApplication::decide_mode()
{
    switch (wake_reason)
    {
        case WakeReason::RtcAlarm:
            // TODO: A low-battery hold may turn this into a recheck-only wake.
            return ApplicationMode::Cycle;

        case WakeReason::ButtonShort:
            return ApplicationMode::Cycle;

        case WakeReason::ButtonLong:
            return ApplicationMode::Portal;

        case WakeReason::WatchdogReset:
            ESP_LOGW(tag, "recovered from watchdog reset; skipping cycle");
            return ApplicationMode::SleepOnly;

        case WakeReason::PowerOn:
        case WakeReason::Unknown:
            return ApplicationMode::SleepOnly;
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
    // 6. Arm the next RTC interval.
    // 7. Disarm watchdog.
}

void MementoApplication::run_portal()
{
    ESP_LOGD(tag, "portal start");

    // TODO:
    // 1. Arm the RTC hard-deadline backstop before enabling Wi-Fi.
    // 2. Start the captive portal.
    // 3. Run until inactive or the hard deadline is reached.
    // 4. Stop the captive portal.
    // 5. Arm the real next-cycle alarm.
}

[[noreturn]] void MementoApplication::go_to_sleep(std::uint32_t next_alarm_epoch)
{
    if (next_alarm_epoch != 0)
    {
        ESP_LOGI(tag, "next alarm at epoch %u", next_alarm_epoch);
        rtc_clock.set_alarm_epoch(next_alarm_epoch);
    }
    else
    {
        ESP_LOGI(tag, "keeping existing alarm schedule");
    }

    sd_card_manager.sleep();

    ESP_LOGI(tag, "entering deep sleep");

    // Nothing may execute after this call.
    power_manager.enter_deep_sleep();
}

} // namespace memento
