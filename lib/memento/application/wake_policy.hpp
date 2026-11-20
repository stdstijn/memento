#pragma once

#include "memento_types.hpp"

namespace memento
{

[[nodiscard]] ApplicationMode mode_for_wake(WakeReason reason, ButtonAction button);

} // namespace memento
