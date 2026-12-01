#include "wifi_credentials_file.hpp"
#include "sd_card_manager.hpp"

#include <Arduino.h>
#include <etl/array.h>

#include <cstddef>

namespace memento
{

namespace
{

constexpr char tag[] = "WifiFile";

constexpr char default_ssid[] = "Memento";
constexpr char default_password[] = "memoment";

constexpr char wifi_file_path[] = "/memento/wifi.txt";
// Two lines of at most 32 and 63 characters fit with room for CRLF and a byte-order mark; a
// larger file is invalid and is not read.
constexpr std::size_t wifi_file_max_bytes = 128;

} // namespace

WifiCredentials load_wifi_credentials(SDCardManager& sd_card_manager)
{
    WifiCredentials defaults;
    defaults.ssid.assign(default_ssid);
    defaults.password.assign(default_password);

    if (!sd_card_manager.get_filesystem().exists(wifi_file_path))
    {
        ESP_LOGI(tag, "wifi.txt missing; using default");
        return defaults;
    }

    FsFile file = sd_card_manager.get_filesystem().open(wifi_file_path, O_RDONLY);
    etl::array<char, wifi_file_max_bytes> buffer{};
    int bytes_read = -1;

    if (file && file.size() <= buffer.size())
    {
        bytes_read = file.read(buffer.data(), buffer.size());
    }
    file.close();

    if (bytes_read < 0)
    {
        ESP_LOGW(tag, "wifi.txt invalid; using default");
        return defaults;
    }

    const etl::optional<WifiCredentials> parsed = parse_wifi_credentials(
        etl::string_view{buffer.data(), static_cast<std::size_t>(bytes_read)});

    if (!parsed)
    {
        ESP_LOGW(tag, "wifi.txt invalid; using default");
        return defaults;
    }

    ESP_LOGI(tag, "using credentials from %s (SSID %s)", wifi_file_path, parsed->ssid.c_str());
    return *parsed;
}

} // namespace memento
