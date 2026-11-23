#pragma once

#include <etl/optional.h>
#include <etl/string.h>
#include <etl/string_view.h>

#include <cstddef>

namespace memento
{

// Limits of `WiFi.softAP`: an SSID of at most 32 bytes and a WPA2 passphrase of 8 to 63
// characters.
inline constexpr std::size_t wifi_ssid_max_length = 32;
inline constexpr std::size_t wifi_password_min_length = 8;
inline constexpr std::size_t wifi_password_max_length = 63;

struct WifiCredentials
{
    etl::string<wifi_ssid_max_length> ssid;
    etl::string<wifi_password_max_length> password;
};

// Parses the contents of `wifi.txt`: line 1 the SSID, line 2 the password, nothing else.
// Accepts LF or CRLF line ends, a missing final newline, trailing empty lines and a leading
// UTF-8 byte-order mark. Spaces are kept, because they are legal in both fields. The SSID may
// hold any bytes (UTF-8 names work); the password must be printable ASCII.
[[nodiscard]] etl::optional<WifiCredentials> parse_wifi_credentials(etl::string_view text);

} // namespace memento
