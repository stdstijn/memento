#pragma once

#include "memento_types.hpp"

#include <cstdint>

namespace memento
{

class PowerManager
{
public:
    PowerManager();

    // Reads the cause before configuring the next sleep
    WakeReason get_wake_reason() const;

    // Arm a relative timer and, when released, the active-low wake button
    [[nodiscard]] bool configure_wake_sources(std::uint32_t interval_seconds, bool button_released);

    // Enables the hardware watchdog with timeout
    [[nodiscard]] bool arm_watchdog(std::uint32_t timeout_miliseconds);

    // Restarts the watchdog timeout; false when the watchdog is not armed
    [[nodiscard]] bool feed_watchdog();

    // Restarts the chip once the timeout passes; never disarmed, deep sleep ends it
    [[nodiscard]] bool arm_restart_backstop(std::uint32_t timeout_miliseconds);

    // Disables the hardware watchdog
    [[nodiscard]] bool disarm_watchdog();

    // Enters deep sleep (no return from this call)
    [[noreturn]] void enter_deep_sleep();
};

} // namespace memento
