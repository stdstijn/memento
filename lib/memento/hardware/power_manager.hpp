#pragma once

#include "memento_types.hpp"

#include <etl/optional.h>

#include <cstdint>

namespace memento
{

// Whether the active-low wake button is armed for the coming sleep; it is not while the button is
// still held, which would wake the frame at once.
enum class ButtonWake : std::uint8_t
{
    Armed,
    TimerOnly,
};

class PowerManager
{
public:
    PowerManager();

    // Reads the cause before configuring the next sleep
    WakeReason get_wake_reason() const;

    // Arm a relative timer and, when `button_wake` is Armed, the active-low wake button
    [[nodiscard]] bool configure_wake_sources(
        std::uint32_t interval_seconds,
        ButtonWake button_wake);

    // Seconds until the timer armed for the previous sleep would fire, 0 once that time has
    // passed; nothing when no timer was armed since the power came on
    [[nodiscard]] etl::optional<std::uint32_t> seconds_until_planned_wake() const;

    // Enables the hardware watchdog with timeout
    [[nodiscard]] bool arm_watchdog(std::uint32_t timeout_milliseconds);

    // Restarts the watchdog timeout; false when the watchdog is not armed
    [[nodiscard]] bool feed_watchdog();

    // Restarts the chip once the timeout passes; never disarmed, deep sleep ends it
    [[nodiscard]] bool arm_restart_backstop(std::uint32_t timeout_milliseconds);

    // Enters deep sleep (no return from this call)
    [[noreturn]] void enter_deep_sleep();

    // True on the first boot of a firmware installed through the portal, until it is confirmed
    [[nodiscard]] bool firmware_pending() const;

    // Accepts a pending firmware, so the next boot does not roll back to the previous one; true
    // only when it accepted one now, and nothing happens for a firmware that is not pending
    [[nodiscard]] bool confirm_firmware();

    // True when the last firmware installed through the portal crashed before it was confirmed and
    // the previous one runs again; until another firmware is installed
    [[nodiscard]] bool firmware_rolled_back() const;

    // Restarts the chip at once (no return from this call)
    [[noreturn]] void restart();
};

} // namespace memento
