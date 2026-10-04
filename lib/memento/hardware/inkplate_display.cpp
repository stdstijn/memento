#include "inkplate_display.hpp"

#include <Arduino.h>
#include <Inkplate.h>
#include <etl/array.h>
#include <etl/ranges.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Display";

constexpr etl::array colors{
    INKPLATE_BLACK,
    INKPLATE_WHITE,
    INKPLATE_GREEN,
    INKPLATE_BLUE,
    INKPLATE_RED,
    INKPLATE_YELLOW,
    INKPLATE_ORANGE,
};

static_assert(
    colors.size() == static_cast<std::size_t>(DisplayColor::Count),
    "Display colors must match the panel palette");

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

void InkplateDisplay::clear()
{
    inkplate.clearDisplay();
}

void InkplateDisplay::refresh()
{
    inkplate.display();
}

bool InkplateDisplay::draw_pixel(int x, int y, DisplayColor color)
{
    const auto index = static_cast<std::size_t>(color);

    if (x < 0 || y < 0 || x >= inkplate.width() || y >= inkplate.height() || index >= colors.size())
    {
        ESP_LOGE(tag, "invalid pixel: x=%d y=%d color=%u", x, y, static_cast<unsigned>(index));
        return false;
    }

    inkplate.drawPixel(x, y, colors[index]);

    return true;
}

void InkplateDisplay::show_diagnostic_pattern()
{
    inkplate.clearDisplay();

    const int display_width_pixel = inkplate.width();
    const int display_height_pixel = inkplate.height();

    int bar_start_x_pixel = 0;

    for (const auto [index, color] : etl::views::enumerate(colors))
    {
        const int bar_end_x_pixel = display_width_pixel * (index + 1) / colors.size();

        inkplate.fillRect(
            bar_start_x_pixel,
            0,
            bar_end_x_pixel - bar_start_x_pixel,
            display_height_pixel,
            color);

        bar_start_x_pixel = bar_end_x_pixel;
    }

    inkplate.display();

    ESP_LOGI(tag, "seven-color diagnostic pattern refreshed");
}

} // namespace memento
