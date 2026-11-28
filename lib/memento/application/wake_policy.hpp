#pragma once

#include "memento_types.hpp"

namespace memento
{

[[nodiscard]] ApplicationMode mode_for_wake(WakeReason reason, ButtonAction button);

// Whether a sleep-only wake reads the saved interval from the card, so its sleep is as long as
// the others. Only a power-on does: after a watchdog reset or a crash the card may be what hung,
// and reading it again could keep the frame restarting instead of sleeping.
[[nodiscard]] bool reads_saved_interval(WakeReason reason);

} // namespace memento
