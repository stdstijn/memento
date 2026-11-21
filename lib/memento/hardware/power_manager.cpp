#include "power_manager.hpp"
#include "board_pins.hpp"

#include <Arduino.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Power";

constexpr std::uint64_t microseconds_per_second = 1000000ULL;
constexpr std::uint32_t milliseconds_per_second = 1000;
constexpr std::uint32_t minimum_watchdog_timeout_ms = milliseconds_per_second;
constexpr std::uint64_t microseconds_per_millisecond = 1000ULL;
// The framework starts the task watchdog watching the idle task on core 0; keep that watch.
constexpr std::uint32_t watchdog_idle_core_mask = 1U << 0;

void restart_from_backstop(void* /*argument*/)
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

bool PowerManager::configure_wake_sources(std::uint32_t interval_seconds, bool button_released)
{
    if (interval_seconds == 0)
    {
        ESP_LOGE(tag, "zero sleep interval is invalid");
        return false;
    }

    const std::uint64_t microseconds =
        static_cast<std::uint64_t>(interval_seconds) * microseconds_per_second;

    const esp_err_t disable_result = esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    if (disable_result != ESP_OK)
    {
        ESP_LOGE(tag, "cannot clear previous wake sources: %d", disable_result);
        return false;
    }

    const esp_err_t timer_result = esp_sleep_enable_timer_wakeup(microseconds);
    if (timer_result != ESP_OK)
    {
        ESP_LOGE(tag, "timer wake configuration failed: %d", timer_result);
        return false;
    }

    if (button_released)
    {
        const esp_err_t button_result = esp_sleep_enable_ext0_wakeup(wake_button_pin, 0);
        if (button_result != ESP_OK)
        {
            ESP_LOGE(tag, "button wake configuration failed: %d", button_result);
            return false;
        }

        ESP_LOGD(tag, "button wake configured on GPIO%u", static_cast<unsigned>(wake_button_pin));
    }
    else
    {
        ESP_LOGW(tag, "button held; timer wake only to avoid immediate wake loop");
    }

    ESP_LOGD(tag, "configured timer wake in %u s", interval_seconds);

    return true;
}

bool PowerManager::arm_watchdog(std::uint32_t timeout_miliseconds)
{
    if (timeout_miliseconds < minimum_watchdog_timeout_ms)
    {
        ESP_LOGE(
            tag,
            "watchdog timeout must be at least %u milliseconds",
            minimum_watchdog_timeout_ms);
        return false;
    }

    const std::uint32_t seconds =
        (timeout_miliseconds + milliseconds_per_second - 1) / milliseconds_per_second;

    esp_task_wdt_config_t config = {};
    config.timeout_ms = seconds * milliseconds_per_second;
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

    ESP_LOGD(tag, "task watchdog armed for %u s", seconds);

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

bool PowerManager::arm_restart_backstop(std::uint32_t timeout_miliseconds)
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
        static_cast<std::uint64_t>(timeout_miliseconds) * microseconds_per_millisecond;

    const esp_err_t start_result = esp_timer_start_once(timer, microseconds);
    if (start_result != ESP_OK)
    {
        ESP_LOGE(tag, "restart backstop start failed: %d", start_result);
        esp_timer_delete(timer);
        return false;
    }

    ESP_LOGI(tag, "restart backstop armed for %u s", timeout_miliseconds / milliseconds_per_second);

    return true;
}

bool PowerManager::disarm_watchdog()
{
    const esp_err_t result = esp_task_wdt_delete(nullptr);
    if (result != ESP_OK)
    {
        ESP_LOGE(tag, "watchdog unsubscribe failed: %d", result);
        return false;
    }

    ESP_LOGD(tag, "task watchdog disarmed");

    return true;
}

[[noreturn]] void PowerManager::enter_deep_sleep()
{
    esp_deep_sleep_start();
}

} // namespace memento
