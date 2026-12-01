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

// The built-in 6x8 font scaled 3x: 18x24 pixels per character, so 32 characters per line fit.
constexpr std::uint8_t message_text_scale = 3;
constexpr int message_character_height_pixel = 24;
constexpr int message_line_height_pixel = 40;

// The built-in font scaled 2x (12x16 pixels) on a label with a little padding, set in from the
// panel's corner.
constexpr std::uint8_t note_text_scale = 2;
constexpr int note_padding_pixel = 8;
constexpr int note_corner_margin_pixel = 8;

} // namespace

InkplateDisplay::InkplateDisplay(Inkplate& inkplate)
    : inkplate(inkplate),
      initialized(false)
{
}

bool InkplateDisplay::initialize()
{
    // begin() ignores a failed framebuffer allocation and then writes through the null pointer,
    // which would panic on every wake, so look for the PSRAM that holds it first.
    if (!psramFound())
    {
        ESP_LOGE(tag, "initialization failed: no PSRAM for the framebuffer");
        return false;
    }

    inkplate.begin();
    initialized = true;

    ESP_LOGD(tag, "initialized");

    return true;
}

void InkplateDisplay::clear()
{
    if (!initialized)
    {
        ESP_LOGE(tag, "clear refused: display not initialized");
        return;
    }

    inkplate.clearDisplay();
}

void InkplateDisplay::refresh()
{
    if (!initialized)
    {
        ESP_LOGE(tag, "refresh refused: display not initialized");
        return;
    }

    inkplate.display();
}

bool InkplateDisplay::draw_pixel(int x, int y, DisplayColor color)
{
    if (!initialized)
    {
        ESP_LOGE(tag, "draw refused: display not initialized");
        return false;
    }

    const auto index = static_cast<std::size_t>(color);

    if (x < 0 || y < 0 || x >= inkplate.width() || y >= inkplate.height() || index >= colors.size())
    {
        ESP_LOGE(tag, "invalid pixel: x=%d y=%d color=%u", x, y, static_cast<unsigned>(index));
        return false;
    }

    inkplate.drawPixel(x, y, colors[index]);

    return true;
}

void InkplateDisplay::draw_note(const char* text)
{
    if (!initialized)
    {
        ESP_LOGE(tag, "note refused: display not initialized");
        return;
    }

    inkplate.setTextSize(note_text_scale);

    std::int16_t bounds_x_pixel = 0;
    std::int16_t bounds_y_pixel = 0;
    std::uint16_t text_width_pixel = 0;
    std::uint16_t text_height_pixel = 0;
    inkplate.getTextBounds(
        text,
        0,
        0,
        &bounds_x_pixel,
        &bounds_y_pixel,
        &text_width_pixel,
        &text_height_pixel);

    const int label_width_pixel = text_width_pixel + 2 * note_padding_pixel;
    const int label_height_pixel = text_height_pixel + 2 * note_padding_pixel;
    const int label_x_pixel = inkplate.width() - note_corner_margin_pixel - label_width_pixel;
    const int label_y_pixel = inkplate.height() - note_corner_margin_pixel - label_height_pixel;

    inkplate.fillRect(
        label_x_pixel,
        label_y_pixel,
        label_width_pixel,
        label_height_pixel,
        INKPLATE_WHITE);
    inkplate.setTextColor(INKPLATE_BLACK);
    inkplate.setCursor(
        label_x_pixel + note_padding_pixel - bounds_x_pixel,
        label_y_pixel + note_padding_pixel - bounds_y_pixel);
    inkplate.print(text);
}

void InkplateDisplay::show_diagnostic_pattern()
{
    if (!initialized)
    {
        ESP_LOGE(tag, "diagnostic pattern refused: display not initialized");
        return;
    }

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

void InkplateDisplay::show_message(etl::span<const char* const> lines)
{
    if (!initialized)
    {
        ESP_LOGE(tag, "message refused: display not initialized");
        return;
    }

    inkplate.clearDisplay();
    inkplate.setTextColor(INKPLATE_BLACK);
    inkplate.setTextSize(message_text_scale);

    const int line_count = static_cast<int>(lines.size());
    const int block_height_pixel =
        (line_count - 1) * message_line_height_pixel + message_character_height_pixel;
    int y_pixel = (inkplate.height() - block_height_pixel) / 2;

    for (const char* line : lines)
    {
        std::int16_t bounds_x_pixel = 0;
        std::int16_t bounds_y_pixel = 0;
        std::uint16_t line_width_pixel = 0;
        std::uint16_t line_height_pixel = 0;
        inkplate.getTextBounds(
            line,
            0,
            0,
            &bounds_x_pixel,
            &bounds_y_pixel,
            &line_width_pixel,
            &line_height_pixel);

        inkplate.setCursor((inkplate.width() - line_width_pixel) / 2, y_pixel);
        inkplate.print(line);
        y_pixel += message_line_height_pixel;
    }

    inkplate.display();

    ESP_LOGI(tag, "message refreshed (%u lines)", static_cast<unsigned>(lines.size()));
}

} // namespace memento
