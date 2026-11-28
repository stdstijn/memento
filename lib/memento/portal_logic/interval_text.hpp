#pragma once

#include <etl/array.h>
#include <etl/optional.h>
#include <etl/string_view.h>

#include <cstdint>

namespace memento
{

// The intervals the portal offers: 3, 6, 12 and 24 hours.
inline constexpr etl::array<std::uint32_t, 4> portal_interval_seconds{10800, 21600, 43200, 86400};

// Reads the interval the page picked as whole seconds, written as plain decimal digits. Returns
// nullopt for anything else and for any value not in portal_interval_seconds.
[[nodiscard]] etl::optional<std::uint32_t> parse_interval_seconds(etl::string_view text);

} // namespace memento
