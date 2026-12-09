#pragma once

#include "memento_types.hpp"

#include <etl/enum_type.h>
#include <etl/optional.h>

#include <cstdint>

namespace memento
{

// What a wake does. Only the application uses it, so it lives with the policy that picks it.
struct ApplicationMode
{
    enum enum_type
    {
        Cycle,
        Portal,
        SleepOnly,
    };

    ETL_DECLARE_ENUM_TYPE(ApplicationMode, std::uint8_t)
    ETL_ENUM_TYPE(Cycle, "Cycle")
    ETL_ENUM_TYPE(Portal, "Portal")
    ETL_ENUM_TYPE(SleepOnly, "SleepOnly")
    ETL_END_ENUM_TYPE
};

// How long a press is held, counted from the first check after boot: a normal tap is already
// released by then. From the short press on the light turns green, from the long press blue.
inline constexpr std::uint32_t short_press_milliseconds = 1000;
inline constexpr std::uint32_t long_press_milliseconds = 5000;

[[nodiscard]] ButtonAction button_action_for(std::uint32_t held_milliseconds);

[[nodiscard]] ApplicationMode mode_for_wake(WakeReason reason, ButtonAction button);

// The sleep after a button wake that does not cycle, such as a tap: what is left of the planned
// sleep, so checking the frame does not put off the next photo, and at least a minute. Without a
// planned wake, or with one further away than any sleep can be, it is the default interval.
[[nodiscard]] std::uint32_t remaining_sleep_seconds(
    etl::optional<std::uint32_t> seconds_until_planned_wake);

// Whether a sleep-only wake reads the saved interval from the card, so its sleep is as long as
// the others. Only a power-on does: after a watchdog reset or a crash the card may be what hung,
// and reading it again could keep the frame restarting instead of sleeping.
[[nodiscard]] bool reads_saved_interval(WakeReason reason);

// Whether cycles stop refreshing the panel to save the battery.
enum class BatteryHold : std::uint8_t
{
    Off,
    On,
};

// The hold after a battery reading (percent, empty without a battery). It starts low and ends only
// well above that, so a voltage that recovers a little after a refresh does not flip it back and
// forth. Without a battery the frame runs on USB and never holds.
[[nodiscard]] BatteryHold battery_hold_after(
    BatteryHold current,
    etl::optional<std::uint8_t> battery_percent);

} // namespace memento
