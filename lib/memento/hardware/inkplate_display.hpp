#pragma once

#include <etl/span.h>
#include <etl/string_view.h>

#include <cstdint>

class Inkplate;

namespace memento
{

enum class DisplayColor : std::uint8_t
{
    Black,
    White,
    Green,
    Blue,
    Red,
    Yellow,
    Orange,
    Count,
};

class InkplateDisplay
{
public:
    explicit InkplateDisplay(Inkplate& inkplate);

    // Returns false when the library could not set up its framebuffer; drawing is then refused.
    [[nodiscard]] bool initialize();

    void clear();
    void refresh();

    [[nodiscard]] bool draw_pixel(int x, int y, DisplayColor color);

    // Draws a short line on a small white label in the bottom-right corner; shown at the next
    // refresh.
    void draw_note(etl::string_view text);

    void show_diagnostic_pattern();

    // Clears the panel, draws the lines as black text on white and refreshes.
    void show_message(etl::span<const char* const> lines);

private:
    Inkplate& inkplate;
    bool initialized = false;
};

} // namespace memento
