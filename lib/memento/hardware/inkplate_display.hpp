#pragma once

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

    void show_diagnostic_pattern();

private:
    Inkplate& inkplate;
    bool initialized = false;
};

} // namespace memento
