#include "state_sequence.hpp"

namespace memento
{

bool sequence_is_newer(std::uint32_t lhs, std::uint32_t rhs)
{
    const std::uint32_t distance = lhs - rhs;
    return distance != 0 && distance < (std::uint32_t{1} << 31);
}

} // namespace memento
