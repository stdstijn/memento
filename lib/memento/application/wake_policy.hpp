#pragma once

#include "memento_types.hpp"

#include <etl/optional.h>

#include <cstdint>

namespace memento
{

[[nodiscard]] ApplicationMode mode_for_wake(WakeReason reason, ButtonAction button);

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
