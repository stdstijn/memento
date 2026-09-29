#include "inkplate_display.hpp"

#include <Arduino.h>

#include <array>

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

void InkplateDisplay::show_diagnostic_pattern()
{
    constexpr std::array colors{
        INKPLATE_BLACK,
        INKPLATE_WHITE,
        INKPLATE_GREEN,
        INKPLATE_BLUE,
        INKPLATE_RED,
        INKPLATE_YELLOW,
        INKPLATE_ORANGE,
    };

    inkplate.clearDisplay();

    const int display_width_pixel = inkplate.width();
    const int display_height_pixel = inkplate.height();

    int bar_start_x_pixel = 0;

    for (std::size_t color_index = 0; color_index < colors.size(); ++color_index)
    {
        const int bar_end_x_pixel = display_width_pixel * (color_index + 1) / colors.size();

        inkplate.fillRect(
            bar_start_x_pixel,
            0,
            bar_end_x_pixel - bar_start_x_pixel,
            display_height_pixel,
            colors[color_index]);

        bar_start_x_pixel = bar_end_x_pixel;
    }

    inkplate.display();

    ESP_LOGI(tag, "seven-color diagnostic pattern refreshed");
}

} // namespace memento
