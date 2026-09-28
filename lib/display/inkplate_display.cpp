#include "inkplate_display.hpp"
#include "logging.hpp"


namespace memento
{

namespace
{

constexpr char tag[] = "Display";

} // namespace

InkplateDisplay::InkplateDisplay(Inkplate& inkplate)
    : inkplate(inkplate)
{
}

void InkplateDisplay::initialize()
{
    inkplate.begin();

    LOGD(tag, "initialized");
}

bool InkplateDisplay::init_sd_card()
{
    if (!inkplate.sdCardInit())
    {
        LOGE(tag, "SD card init failed");
        return false;
    }

    return true;
}

void InkplateDisplay::sleep_sd_card()
{
    inkplate.sdCardSleep();
}

} // namespace memento
