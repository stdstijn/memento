#pragma once

#include <cstdint>

namespace memento
{

[[nodiscard]] bool sequence_is_newer(std::uint32_t lhs, std::uint32_t rhs);

} // namespace memento
