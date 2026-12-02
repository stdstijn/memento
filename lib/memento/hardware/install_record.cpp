#include "install_record.hpp"

#include <Arduino.h>
#include <Preferences.h>

#include <cstring>

namespace memento
{

namespace
{

constexpr char tag[] = "Install";

constexpr char nvs_namespace[] = "memento";
constexpr char version_key[] = "fw_version";
constexpr char installed_key[] = "fw_installed";

// Room for any `git describe` version and its terminator; a longer stored one does not match.
constexpr std::size_t stored_version_capacity = 48;

} // namespace

bool InstallRecord::save(const char* version, std::uint32_t installed_epoch)
{
    Preferences preferences;
    if (!preferences.begin(nvs_namespace))
    {
        ESP_LOGE(tag, "install time not saved: NVS not available");
        return false;
    }

    const bool version_saved = preferences.putString(version_key, version) > 0;
    const bool time_saved = preferences.putUInt(installed_key, installed_epoch) > 0;
    preferences.end();

    if (!version_saved || !time_saved)
    {
        ESP_LOGE(tag, "install time not saved: NVS write failed");
        return false;
    }

    ESP_LOGI(tag, "saved install of %s at %u", version, static_cast<unsigned>(installed_epoch));
    return true;
}

etl::optional<std::uint32_t> InstallRecord::installed_epoch_of(const char* running_version)
{
    // Read-write, because a read-only open of a namespace never written logs an error; nothing is
    // written here.
    Preferences preferences;
    if (!preferences.begin(nvs_namespace))
    {
        return etl::nullopt;
    }

    etl::optional<std::uint32_t> installed_epoch;
    char stored_version[stored_version_capacity] = "";

    // Reading a missing key logs an error, so each is looked up first.
    if (preferences.isKey(version_key) && preferences.isKey(installed_key) &&
        preferences.getString(version_key, stored_version, sizeof(stored_version)) > 0 &&
        std::strcmp(stored_version, running_version) == 0)
    {
        installed_epoch = preferences.getUInt(installed_key);
    }

    preferences.end();
    return installed_epoch;
}

} // namespace memento
