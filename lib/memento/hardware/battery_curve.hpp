#pragma once

#include <etl/optional.h>

#include <cstdint>

namespace memento
{

// State of charge (0-100) of the frame's LiPo cell from a resting voltage. Empty when the reading
// cannot come from a battery: none fitted, USB power only, or a failed read.
[[nodiscard]] etl::optional<std::uint8_t> battery_percent(std::uint32_t millivolt);

} // namespace memento
