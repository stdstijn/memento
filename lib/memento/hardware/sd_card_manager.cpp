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
    if (!initialized)
    {
        return;
    }

    inkplate.sdCardSleep();
    initialized = false;

    ESP_LOGD(tag, "card powered down");
}

bool SDCardManager::is_initialized() const
{
    return initialized;
}

} // namespace memento
