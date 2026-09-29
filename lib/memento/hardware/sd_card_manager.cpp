#include "sd_card_manager.hpp"

#include <Arduino.h>
#include <SD.h>

namespace memento
{

namespace
{

constexpr char tag[] = "SD";

} // namespace

SDCardManager::SDCardManager(Inkplate& inkplate)
    : inkplate(inkplate),
      initialized(false)
{
}

bool SDCardManager::initialize()
{
    if (!inkplate.sdCardInit())
    {
        ESP_LOGE(tag, "card init failed");
        initialized = false;
        return false;
    }

    initialized = true;

    ESP_LOGD(tag, "initialized");
    return initialized;
}

fs::FS& SDCardManager::get_filesystem()
{
    if (!initialized)
    {
        ESP_LOGW(tag, "filesystem accessed before initialization");
    }

    // Return reference to SD filesystem
    return SD;
}

void SDCardManager::sleep()
{
    if (!initialized)
    {
        return;
    }

    inkplate.sdCardSleep();
    initialized = false;
}

bool SDCardManager::is_initialized() const
{
    return initialized;
}

} // namespace memento
