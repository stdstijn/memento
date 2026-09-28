#include "power_manager.hpp"

#include <Arduino.h>
#include <esp_sleep.h>

namespace memento
{

PowerManager::PowerManager()
    : m_wake_reason(WakeReason::Unknown)
{
}

WakeReason PowerManager::get_wake_reason() const
{
    return m_wake_reason;
}

void PowerManager::configure_ext_wake_sources()
{
    // TODO: Configure RTC alarm and button wake sources
    // This will be implemented when integrating with RTC/button
}

void PowerManager::arm_watchdog(std::uint32_t timeout_ms)
{
    // TODO: Configure hardware watchdog
    // Use esp_task_wdt_init() and esp_task_wdt_add()
}

void PowerManager::disarm_watchdog()
{
    // TODO: Disable watchdog
}

[[noreturn]] void PowerManager::enter_deep_sleep()
{
    // Make sure pending log output reaches the host before the core powers down.
    Serial.flush();

    esp_deep_sleep_start();

    // Unreachable, but needed for compiler
    while (true)
    {
    }
}

} // namespace memento
