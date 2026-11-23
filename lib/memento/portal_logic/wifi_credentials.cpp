#include "wifi_credentials.hpp"

namespace memento
{

namespace
{

// Windows Notepad may save UTF-8 with this prefix; it is not part of the SSID.
constexpr etl::string_view utf8_byte_order_mark{"\xEF\xBB\xBF"};
constexpr char first_printable_character = ' ';
constexpr char last_printable_character = '~';

// Removes the first line from `rest` and returns it without its LF or CRLF ending.
etl::string_view take_line(etl::string_view& rest)
{
    const std::size_t line_end = rest.find('\n');
    etl::string_view line = rest.substr(0, line_end);

    if (line_end == etl::string_view::npos)
    {
        rest = etl::string_view{};
    }
    else
    {
        rest.remove_prefix(line_end + 1);
    }

    if (!line.empty() && line.back() == '\r')
    {
        line.remove_suffix(1);
    }

    return line;
}

bool is_valid_ssid(etl::string_view ssid)
{
    if (ssid.empty() || ssid.size() > wifi_ssid_max_length)
    {
        return false;
    }

    // A stray CR would end up in the network name; a NUL would cut the C string short.
    return ssid.find('\r') == etl::string_view::npos && ssid.find('\0') == etl::string_view::npos;
}

bool is_valid_password(etl::string_view password)
{
    if (password.size() < wifi_password_min_length || password.size() > wifi_password_max_length)
    {
        return false;
    }

    for (const char character : password)
    {
        if (character < first_printable_character || character > last_printable_character)
        {
            return false;
        }
    }

    return true;
}

} // namespace

etl::optional<WifiCredentials> parse_wifi_credentials(etl::string_view text)
{
    if (text.starts_with(utf8_byte_order_mark))
    {
        text.remove_prefix(utf8_byte_order_mark.size());
    }

    const etl::string_view ssid = take_line(text);
    const etl::string_view password = take_line(text);

    while (!text.empty())
    {
        if (!take_line(text).empty())
        {
            return etl::nullopt;
        }
    }

    if (!is_valid_ssid(ssid) || !is_valid_password(password))
    {
        return etl::nullopt;
    }

    WifiCredentials credentials;
    credentials.ssid.assign(ssid.begin(), ssid.end());
    credentials.password.assign(password.begin(), password.end());
    return credentials;
}

} // namespace memento
