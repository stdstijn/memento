#include "inkplate_display.hpp"

namespace memento
{

InkplateDisplay::InkplateDisplay(Inkplate& inkplate)
    : inkplate(inkplate)
{
}

void InkplateDisplay::initialize()
{
    inkplate.begin();
}

bool InkplateDisplay::init_sd_card()
{
    return inkplate.sdCardInit();
}

void InkplateDisplay::sleep_sd_card()
{
    inkplate.sdCardSleep();
}

} // namespace memento
