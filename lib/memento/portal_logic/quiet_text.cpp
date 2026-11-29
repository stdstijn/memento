#include "quiet_text.hpp"

#include <etl/algorithm.h>

namespace memento
{

namespace
{

constexpr etl::string_view off_text = "off";
constexpr char separator = ' ';
constexpr std::size_t max_hour_digits = 2;
constexpr std::uint8_t hours_per_day = 24;
constexpr std::uint8_t decimal_base = 10;
constexpr etl::string_view rule_punctuation = "+-:,./<>";

etl::optional<std::uint8_t> parse_hour(etl::string_view text)
{
    if (text.empty() || text.size() > max_hour_digits)
    {
        return etl::nullopt;
    }

    std::uint8_t hour = 0;
    for (const char character : text)
    {
        if (character < '0' || character > '9')
        {
            return etl::nullopt;
        }

        hour = static_cast<std::uint8_t>(hour * decimal_base + (character - '0'));
    }

    if (hour >= hours_per_day)
    {
        return etl::nullopt;
    }

    return hour;
}

bool is_rule_character(char character)
{
    const bool is_letter =
        (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
    const bool is_digit = character >= '0' && character <= '9';
    const bool is_punctuation = rule_punctuation.find(character) != etl::string_view::npos;

    return is_letter || is_digit || is_punctuation;
}

// Splits off the text before the first separator; the rest follows it.
etl::optional<etl::string_view> take_field(etl::string_view& text)
{
    const std::size_t end = text.find(separator);
    if (end == etl::string_view::npos)
    {
        return etl::nullopt;
    }

    const etl::string_view field = text.substr(0, end);
    text.remove_prefix(end + 1);

    return field;
}

} // namespace

etl::optional<QuietSetting> parse_quiet_setting(etl::string_view text)
{
    if (text == off_text)
    {
        return QuietSetting{0, 0, {}};
    }

    const etl::optional<etl::string_view> start_text = take_field(text);
    if (!start_text.has_value())
    {
        return etl::nullopt;
    }

    const etl::optional<etl::string_view> end_text = take_field(text);
    if (!end_text.has_value())
    {
        return etl::nullopt;
    }

    const etl::optional<std::uint8_t> start_hour = parse_hour(*start_text);
    const etl::optional<std::uint8_t> end_hour = parse_hour(*end_text);
    if (!start_hour.has_value() || !end_hour.has_value() || *start_hour == *end_hour)
    {
        return etl::nullopt;
    }

    const etl::string_view rule = text;
    if (rule.empty() || rule.size() > max_time_zone_rule_length ||
        !etl::all_of(rule.begin(), rule.end(), is_rule_character))
    {
        return etl::nullopt;
    }

    return QuietSetting{*start_hour, *end_hour, TimeZoneRule(rule.data(), rule.size())};
}

} // namespace memento
