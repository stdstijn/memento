#pragma once

#include "memento_types.hpp"

#include <cstdint>

namespace memento
{

class PowerManager
{
public:
    PowerManager();

    // Detects the wake reason from the ESP32's wakeup cause register
    WakeReason get_wake_reason() const;

    // Configures external wake sources (RTC alarm, button)
    void configure_ext_wake_sources();

    // Enables the hardware watchdog with timeout
    void arm_watchdog(std::uint32_t timeout_ms);

    // Disables the hardware watchdog
    void disarm_watchdog();

    // Enters deep sleep (no return from this call)
    [[noreturn]] void enter_deep_sleep();

private:
    WakeReason m_wake_reason = WakeReason::Unknown;
};

} // namespace memento
