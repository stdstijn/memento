#pragma once

#include "memento_types.hpp"

#include <etl/optional.h>
#include <etl/string_view.h>

#include <cstdint>

namespace memento
{

// The quiet hours the page picked, with the phone's time-zone rule. Equal hours mean none.
struct QuietSetting
{
    std::uint8_t start_hour;
    std::uint8_t end_hour;
    TimeZoneRule time_zone_rule;
};

// Reads the page's quiet-hours text: "off", or the start hour, the end hour and the rule
// separated by single spaces, as in "22 7 STD-1DST,M3.5.0,M10.5.0/3". Hours are one or two
// digits below 24 and must differ. The rule is 1 to 47 characters from the POSIX TZ alphabet
// (letters, digits and + - : , . / < >); its meaning is left to the C library. "off" gives equal
// hours and an empty rule. Returns nullopt for anything else.
[[nodiscard]] etl::optional<QuietSetting> parse_quiet_setting(etl::string_view text);

} // namespace memento
