#pragma once

#include <cstdint>

namespace memento
{

// The local hours in which the frame shows no new photo: from start_hour up to, not including,
// end_hour. The window may wrap past midnight, as 22 to 7 does; equal hours make it empty.
struct QuietHours
{
    std::uint8_t start_hour;
    std::uint8_t end_hour;
};

// How long to sleep so the next wake is not inside the quiet hours: the interval, stretched to
// the end of the quiet hours when it would end inside them. It works on local wall-clock time,
// so on a daylight-saving night the stretched wake can be an hour off.
// local_second_of_day is the local time now in seconds since midnight, below 86400.
[[nodiscard]] std::uint32_t quiet_sleep_seconds(
    std::uint32_t local_second_of_day,
    std::uint32_t interval_seconds,
    QuietHours quiet);

} // namespace memento
