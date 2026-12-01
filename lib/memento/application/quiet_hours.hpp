#pragma once

#include "memento_types.hpp"

#include <etl/optional.h>

#include <cstdint>
#include <ctime>

namespace memento
{

// The local hours in which the frame shows no new photo: from start_hour up to, not including,
// end_hour. The window may wrap past midnight, as 22 to 7 does; equal hours make it empty.
struct QuietHours
{
    std::uint8_t start_hour;
    std::uint8_t end_hour;
};

// The local time of day in seconds since midnight at the UTC instant `utc`, by the POSIX TZ rule.
// TZ is set only for this conversion: the Inkplate library's RTC epoch functions convert through
// it, so everywhere else it stays unset and the RTC keeps UTC.
[[nodiscard]] std::uint32_t local_second_of_day(std::time_t utc, const TimeZoneRule& rule);

// How long to sleep so the next wake is not inside the quiet hours: the interval, stretched to
// the end of the quiet hours when it would end inside them. It works on local wall-clock time,
// so on a daylight-saving night the stretched wake can be an hour off.
// local_second_of_day is the local time now in seconds since midnight, below 86400.
[[nodiscard]] std::uint32_t quiet_sleep_seconds(
    std::uint32_t local_second_of_day,
    std::uint32_t interval_seconds,
    QuietHours quiet);

// The saved interval, stretched past the quiet hours when it would end inside them. It stays as it
// is without quiet hours, without a time-zone rule, and without a reading of the clock.
[[nodiscard]] std::uint32_t sleep_seconds_for(
    const FrameState& state,
    etl::optional<std::time_t> utc_now);

} // namespace memento
