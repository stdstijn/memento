#include "sd_card_manager.hpp"
#include "logging.hpp"

#include <SD.h>

namespace memento
{

namespace
{

constexpr char tag[] = "SD";

} // namespace

SDCardManager::SDCardManager()
    : initialized(false)
{
}

bool SDCardManager::initialize()
{
    // TODO: Initialize SD card via Inkplate library
    // For now, assume SD is already initialized by Inkplate::begin()
    initialized = true;

    LOGD(tag, "initialized");
    return initialized;
}

fs::FS& SDCardManager::get_filesystem()
{
    if (!initialized)
    {
        LOGW(tag, "filesystem accessed before initialization");
    }

    // Return reference to SD filesystem
    return SD;
}

void SDCardManager::sleep()
{
    // TODO: Power down SD card
}

bool SDCardManager::is_initialized() const
{
    return initialized;
}

} // namespace memento
