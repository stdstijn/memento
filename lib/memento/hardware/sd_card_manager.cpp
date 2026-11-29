#include "sd_card_manager.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "SD";

} // namespace

SDCardManager::SDCardManager(Inkplate& inkplate)
    : inkplate(inkplate),
      initialized(false),
      power_requested(false)
{
}

bool SDCardManager::initialize()
{
    power_requested = true;

    if (!inkplate.sdCardInit())
    {
        ESP_LOGE(tag, "card init failed");
        initialized = false;
        return false;
    }

    initialized = true;

    ESP_LOGI(tag, "card mounted");

    return true;
}

SdFat& SDCardManager::get_filesystem()
{
    if (!initialized)
    {
        ESP_LOGE(tag, "filesystem accessed before initialization");
    }

    return inkplate.getSdFat();
}

void SDCardManager::sleep()
{
    if (!power_requested)
    {
        return;
    }

    inkplate.sdCardSleep();

    initialized = false;
    power_requested = false;

    ESP_LOGD(tag, "card powered down");
}

bool SDCardManager::is_initialized() const
{
    return initialized;
}

bool SDCardManager::ensure_directory(const char* path)
{
    SdFat& filesystem = get_filesystem();

    if (filesystem.exists(path))
    {
        return true;
    }
    if (!filesystem.mkdir(path, true))
    {
        ESP_LOGE(tag, "cannot create %s", path);
        return false;
    }

    ESP_LOGI(tag, "created %s", path);
    return true;
}

bool SDCardManager::replace_file(const char* temp_path, const char* path)
{
    SdFat& filesystem = get_filesystem();

    if (filesystem.exists(path) && !filesystem.remove(path))
    {
        ESP_LOGE(tag, "cannot replace %s", path);
        return false;
    }
    if (!filesystem.rename(temp_path, path))
    {
        ESP_LOGE(tag, "cannot rename %s to %s", temp_path, path);
        return false;
    }

    return true;
}

bool SDCardManager::remove_file_if_present(const char* path)
{
    SdFat& filesystem = get_filesystem();

    if (!filesystem.exists(path))
    {
        return true;
    }
    if (!filesystem.remove(path))
    {
        ESP_LOGW(tag, "cannot remove %s", path);
        return false;
    }

    ESP_LOGI(tag, "removed %s", path);
    return true;
}

} // namespace memento
