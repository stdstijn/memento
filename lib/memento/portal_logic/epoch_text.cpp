#include "epoch_text.hpp"

#include <etl/limits.h>

namespace memento
{

namespace
{

// The largest 32-bit number has ten digits; longer text cannot fit.
constexpr std::size_t max_epoch_digits = 10;
constexpr std::uint64_t decimal_base = 10;

} // namespace

etl::optional<std::uint32_t> parse_epoch_seconds(etl::string_view text)
{
    if (text.empty() || text.size() > max_epoch_digits)
    {
        return etl::nullopt;
    }

    std::uint64_t value = 0;
    for (const char character : text)
    {
        if (character < '0' || character > '9')
        {
            return etl::nullopt;
        }
        value = value * decimal_base + static_cast<std::uint64_t>(character - '0');
    }

    if (value < earliest_valid_epoch || value > etl::numeric_limits<std::uint32_t>::max())
    {
        return etl::nullopt;
    }

    return static_cast<std::uint32_t>(value);
}

} // namespace memento
