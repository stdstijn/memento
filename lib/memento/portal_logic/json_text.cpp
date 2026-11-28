#include "json_text.hpp"

#include <cstddef>
#include <cstdio>

namespace memento
{

namespace
{

constexpr char quote = '"';
constexpr char backslash = '\\';
constexpr unsigned char first_printable_byte = 0x20;
constexpr std::size_t two_character_escape_length = 2;

bool needs_backslash(char character)
{
    return character == quote || character == backslash;
}

bool is_control_byte(char character)
{
    return static_cast<unsigned char>(character) < first_printable_byte;
}

std::size_t escaped_length(etl::string_view text)
{
    std::size_t length = json_quotes_length;
    for (const char character : text)
    {
        if (needs_backslash(character))
        {
            length += two_character_escape_length;
        }
        else if (is_control_byte(character))
        {
            length += json_longest_escape_length;
        }
        else
        {
            length += 1;
        }
    }

    return length;
}

} // namespace

bool append_json_string(etl::istring& out, etl::string_view text)
{
    if (escaped_length(text) > out.available())
    {
        return false;
    }

    out.push_back(quote);
    for (const char character : text)
    {
        if (needs_backslash(character))
        {
            out.push_back(backslash);
            out.push_back(character);
        }
        else if (is_control_byte(character))
        {
            char escape[json_longest_escape_length + 1];
            std::snprintf(
                escape,
                sizeof(escape),
                "\\u%04x",
                static_cast<unsigned>(static_cast<unsigned char>(character)));
            out.append(escape);
        }
        else
        {
            out.push_back(character);
        }
    }
    out.push_back(quote);

    return true;
}

} // namespace memento
