#pragma once

#include <etl/bitset.h>
#include <etl/enum_type.h>
#include <etl/string.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

inline constexpr std::uint32_t default_interval_seconds = 6 * 60 * 60;

inline constexpr std::size_t max_image_id_length = 16;
inline constexpr std::size_t max_images = 1000;

using ImageId = etl::string<max_image_id_length>;

// Ids are lowercase letters and digits, so they are safe in paths, URLs and JSON.
[[nodiscard]] constexpr bool is_image_id_character(char character)
{
    return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
}

// A POSIX TZ rule such as "STD-1DST,M3.5.0,M10.5.0/3", written by the portal page.
inline constexpr std::size_t max_time_zone_rule_length = 47;

using TimeZoneRule = etl::string<max_time_zone_rule_length>;

// Letters, digits and the rule's punctuation, so a rule is safe in JSON and in the TZ variable.
[[nodiscard]] constexpr bool is_time_zone_rule_character(char character)
{
    constexpr etl::string_view punctuation = "+-:,./<>";

    const bool is_letter =
        (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
    const bool is_digit = character >= '0' && character <= '9';
    const bool is_punctuation = punctuation.find(character) != etl::string_view::npos;

    return is_letter || is_digit || is_punctuation;
}

using ShownImages = etl::bitset<max_images>;

struct FrameState
{
    // The photo currently onb display.
    ImageId current_image_id;
    // The photo the next cycle shows instead of drawing one; empty when none was picked.
    ImageId next_image_id;

    ShownImages shown_images;

    std::uint32_t interval_seconds = default_interval_seconds;
    std::uint32_t sequence_number = 0;
    std::uint32_t collection_fingerprint = 0;

    bool low_battery_hold = false;

    // Local hours without a new photo, from start up to end; equal hours mean none.
    std::uint8_t quiet_start_hour = 0;
    std::uint8_t quiet_end_hour = 0;
    // The rule that turns the RTC's UTC into local time for the quiet hours; empty when unknown.
    TimeZoneRule time_zone_rule;
};

struct WakeReason
{
    enum enum_type
    {
        PowerOn,
        Timer,
        Button,
        WatchdogReset,
        Unknown,
    };

    ETL_DECLARE_ENUM_TYPE(WakeReason, std::uint8_t)
    ETL_ENUM_TYPE(PowerOn, "PowerOn")
    ETL_ENUM_TYPE(Timer, "Timer")
    ETL_ENUM_TYPE(Button, "Button")
    ETL_ENUM_TYPE(WatchdogReset, "WatchdogReset")
    ETL_ENUM_TYPE(Unknown, "Unknown")
    ETL_END_ENUM_TYPE
};

struct ApplicationMode
{
    enum enum_type
    {
        Cycle,
        Portal,
        SleepOnly,
    };

    ETL_DECLARE_ENUM_TYPE(ApplicationMode, std::uint8_t)
    ETL_ENUM_TYPE(Cycle, "Cycle")
    ETL_ENUM_TYPE(Portal, "Portal")
    ETL_ENUM_TYPE(SleepOnly, "SleepOnly")
    ETL_END_ENUM_TYPE
};

struct ButtonAction
{
    enum enum_type
    {
        Short,
        Long,
        None,
    };

    ETL_DECLARE_ENUM_TYPE(ButtonAction, std::uint8_t)
    ETL_ENUM_TYPE(Short, "Short")
    ETL_ENUM_TYPE(Long, "Long")
    ETL_ENUM_TYPE(None, "None")
    ETL_END_ENUM_TYPE
};

} // namespace memento
