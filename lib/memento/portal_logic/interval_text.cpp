#include "interval_text.hpp"

#include <etl/algorithm.h>

namespace memento
{

namespace
{

// The largest offered interval has five digits; longer text cannot be one of them.
constexpr std::size_t max_interval_digits = 5;
constexpr std::uint32_t decimal_base = 10;

} // namespace

etl::optional<std::uint32_t> parse_interval_seconds(etl::string_view text)
{
    if (text.empty() || text.size() > max_interval_digits)
    {
        return etl::nullopt;
    }

    std::uint32_t value = 0;
    for (const char character : text)
    {
        if (character < '0' || character > '9')
        {
            return etl::nullopt;
        }
        value = value * decimal_base + static_cast<std::uint32_t>(character - '0');
    }

    const auto* const offered =
        etl::find(portal_interval_seconds.begin(), portal_interval_seconds.end(), value);
    if (offered == portal_interval_seconds.end())
    {
        return etl::nullopt;
    }

    return value;
}

} // namespace memento
