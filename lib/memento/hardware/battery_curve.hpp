#pragma once

#include <etl/optional.h>

#include <cstdint>

namespace memento
{

// State of charge (0-100) of the frame's LiPo cell from a resting voltage. Empty when the reading
// cannot come from a battery: a failed read or a voltage below what a cell can hold. USB power
// alone with no battery fitted reads like a charged cell (about 4.1 V, seen as 90%), so it is not
// recognized here.
[[nodiscard]] etl::optional<std::uint8_t> battery_percent(std::uint32_t millivolt);

} // namespace memento
