#pragma once

#include <etl/optional.h>
#include <etl/string_view.h>

#include <cstdint>

namespace memento
{

// 2024-01-01 00:00:00 UTC. A phone's clock is never earlier, so an earlier time is a broken one.
inline constexpr std::uint32_t earliest_valid_epoch = 1704067200;

// Reads the phone's time as whole seconds since 1970 in UTC, written as plain decimal digits.
// Returns nullopt for anything else: empty text, signs, spaces, a fraction, a time before
// earliest_valid_epoch or one past what the RTC's 32-bit epoch can hold (2106).
[[nodiscard]] etl::optional<std::uint32_t> parse_epoch_seconds(etl::string_view text);

} // namespace memento
