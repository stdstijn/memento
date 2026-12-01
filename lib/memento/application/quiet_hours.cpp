#include "quiet_hours.hpp"

#include <cstdlib>

namespace memento
{

namespace
{

constexpr std::uint32_t seconds_per_minute = 60;
constexpr std::uint32_t seconds_per_hour = 3600;
constexpr std::uint32_t seconds_per_day = 86400;

bool is_quiet(std::uint32_t second_of_day, QuietHours quiet)
{
    const std::uint32_t start = quiet.start_hour * seconds_per_hour;
    const std::uint32_t end = quiet.end_hour * seconds_per_hour;

    if (start <= end)
    {
        return second_of_day >= start && second_of_day < end;
    }

    return second_of_day >= start || second_of_day < end;
}

} // namespace

std::uint32_t local_second_of_day(std::time_t utc, const TimeZoneRule& rule)
{
    setenv("TZ", rule.c_str(), 1);
    tzset();
    std::tm local{};
    localtime_r(&utc, &local);
    unsetenv("TZ");
    tzset();

    return static_cast<std::uint32_t>(local.tm_hour) * seconds_per_hour +
           static_cast<std::uint32_t>(local.tm_min) * seconds_per_minute +
           static_cast<std::uint32_t>(local.tm_sec);
}

std::uint32_t quiet_sleep_seconds(
    std::uint32_t local_second_of_day,
    std::uint32_t interval_seconds,
    QuietHours quiet)
{
    const std::uint32_t wake_second_of_day =
        (local_second_of_day + interval_seconds) % seconds_per_day;

    if (!is_quiet(wake_second_of_day, quiet))
    {
        return interval_seconds;
    }

    const std::uint32_t end = quiet.end_hour * seconds_per_hour;
    const std::uint32_t until_end = (end + seconds_per_day - wake_second_of_day) % seconds_per_day;

    return interval_seconds + until_end;
}

} // namespace memento
