#include "power_manager.hpp"
#include "board_pins.hpp"

#include <Arduino.h>
#include <esp_ota_ops.h>
#include <esp_rtc_time.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>

#include <limits>

namespace memento
{

namespace
{

constexpr char tag[] = "Power";

constexpr std::uint64_t microseconds_per_second = 1000000ULL;
constexpr std::uint32_t milliseconds_per_second = 1000;
constexpr std::uint64_t microseconds_per_millisecond = 1000ULL;
// The framework starts the task watchdog watching the idle task on core 0; keep that watch.
constexpr std::uint32_t watchdog_idle_core_mask = 1U << 0;

// When the armed timer fires, on the RTC counter, which keeps counting through deep sleep; 0 when
// no timer was armed since the power came on. RTC_DATA_ATTR keeps it through deep sleep, not
// through a power loss.
RTC_DATA_ATTR constinit std::uint64_t planned_wake_microseconds = 0;

void restart_from_backstop(void*)
{
    ESP_LOGW(tag, "restart backstop fired; restarting");
    esp_restart();
}

} // namespace

PowerManager::PowerManager() = default;

WakeReason PowerManager::get_wake_reason() const
{
    switch (esp_sleep_get_wakeup_cause())
    {
        case ESP_SLEEP_WAKEUP_EXT0:
        {
            return WakeReason::Button;
        }
        case ESP_SLEEP_WAKEUP_TIMER:
        {
            return WakeReason::Timer;
        }
        default:
        {
            // Not a wake from deep sleep or a source the frame never arms: reset reason decides.
            break;
        }
    }

    switch (esp_reset_reason())
    {
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
        {
            return WakeReason::WatchdogReset;
        }
        case ESP_RST_POWERON:
        {
            return WakeReason::PowerOn;
        }
        default:
        {
            return WakeReason::Unknown;
        }
    }
}

bool PowerManager::configure_wake_sources(std::uint32_t interval_seconds, ButtonWake button_wake)
{
    if (interval_seconds == 0)
    {
        ESP_LOGE(tag, "zero sleep interval is invalid");
        return false;
    }

    // The button is armed before the timer and a failure of one does not skip the other, so a
    // failing timer still leaves the button to wake the frame.
    bool button_configured = true;

    if (button_wake == ButtonWake::Armed)
    {
        const esp_err_t button_result = esp_sleep_enable_ext0_wakeup(wake_button_pin, 0);
        if (button_result != ESP_OK)
        {
            ESP_LOGE(tag, "button wake configuration failed: %d", button_result);
            button_configured = false;
        }
        else
        {
            ESP_LOGD(
                tag,
                "button wake configured on GPIO%u",
                static_cast<unsigned>(wake_button_pin));
        }
    }
    else
    {
        ESP_LOGW(tag, "button held; timer wake only to avoid immediate wake loop");
    }

    const std::uint64_t microseconds =
        static_cast<std::uint64_t>(interval_seconds) * microseconds_per_second;

    const esp_err_t timer_result = esp_sleep_enable_timer_wakeup(microseconds);
    if (timer_result != ESP_OK)
    {
        ESP_LOGE(tag, "timer wake configuration failed: %d", timer_result);
        return false;
    }

    planned_wake_microseconds = esp_rtc_get_time_us() + microseconds;

    ESP_LOGD(tag, "configured timer wake in %u s", interval_seconds);

    return button_configured;
}

etl::optional<std::uint32_t> PowerManager::seconds_until_planned_wake() const
{
    if (planned_wake_microseconds == 0)
    {
        return etl::nullopt;
    }

    const std::uint64_t now_microseconds = esp_rtc_get_time_us();
    if (now_microseconds >= planned_wake_microseconds)
    {
        return 0;
    }

    const std::uint64_t seconds =
        (planned_wake_microseconds - now_microseconds) / microseconds_per_second;

    // Only a corrupted value can be this far off; the policy does not trust it either.
    if (seconds > std::numeric_limits<std::uint32_t>::max())
    {
        return std::numeric_limits<std::uint32_t>::max();
    }

    return static_cast<std::uint32_t>(seconds);
}

bool PowerManager::arm_watchdog(std::uint32_t timeout_milliseconds)
{
    esp_task_wdt_config_t config = {};
    config.timeout_ms = timeout_milliseconds;
    config.idle_core_mask = watchdog_idle_core_mask;
    config.trigger_panic = true;

    // The framework has already started the watchdog, so it is reconfigured, not initialized.
    const esp_err_t init_result = esp_task_wdt_reconfigure(&config);
    if (init_result != ESP_OK)
    {
        ESP_LOGE(tag, "cannot configure task watchdog: %d", init_result);
        return false;
    }

    const esp_err_t add_result = esp_task_wdt_add(nullptr);
    if (add_result != ESP_OK)
    {
        ESP_LOGE(tag, "watchdog subscription failed: %d", add_result);
        return false;
    }

    ESP_LOGI(tag, "task watchdog armed for %u s", timeout_milliseconds / milliseconds_per_second);

    return true;
}

bool PowerManager::feed_watchdog()
{
    const esp_err_t result = esp_task_wdt_reset();
    if (result != ESP_OK)
    {
        ESP_LOGE(tag, "watchdog feed failed: %d", result);
        return false;
    }

    return true;
}

bool PowerManager::arm_restart_backstop(std::uint32_t timeout_milliseconds)
{
    esp_timer_create_args_t timer_arguments{};
    timer_arguments.callback = &restart_from_backstop;
    timer_arguments.dispatch_method = ESP_TIMER_TASK;
    timer_arguments.name = "restart_backstop";

    esp_timer_handle_t timer = nullptr;

    const esp_err_t create_result = esp_timer_create(&timer_arguments, &timer);
    if (create_result != ESP_OK)
    {
        ESP_LOGE(tag, "restart backstop creation failed: %d", create_result);
        return false;
    }

    const std::uint64_t microseconds =
        static_cast<std::uint64_t>(timeout_milliseconds) * microseconds_per_millisecond;

    const esp_err_t start_result = esp_timer_start_once(timer, microseconds);
    if (start_result != ESP_OK)
    {
        ESP_LOGE(tag, "restart backstop start failed: %d", start_result);
        esp_timer_delete(timer);
        return false;
    }

    ESP_LOGI(
        tag,
        "restart backstop armed for %u s",
        timeout_milliseconds / milliseconds_per_second);

    return true;
}

[[noreturn]] void PowerManager::enter_deep_sleep()
{
    esp_deep_sleep_start();
}

bool PowerManager::firmware_pending() const
{
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;

    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK)
    {
        return false;
    }

    return state == ESP_OTA_IMG_PENDING_VERIFY;
}

bool PowerManager::confirm_firmware()
{
    if (!firmware_pending())
    {
        return false;
    }

    const esp_err_t result = esp_ota_mark_app_valid_cancel_rollback();
    if (result != ESP_OK)
    {
        ESP_LOGE(
            tag,
            "firmware not confirmed (%s); the next boot runs the previous one",
            esp_err_to_name(result));
        return false;
    }

    ESP_LOGI(tag, "firmware confirmed");
    return true;
}

bool PowerManager::firmware_rolled_back() const
{
    return esp_ota_get_last_invalid_partition() != nullptr;
}

[[noreturn]] void PowerManager::restart()
{
    esp_restart();
}

} // namespace memento
