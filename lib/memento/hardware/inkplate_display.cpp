#include "inkplate_display.hpp"

#include <Arduino.h>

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

    ESP_LOGD(tag, "initialized");
}

} // namespace memento
