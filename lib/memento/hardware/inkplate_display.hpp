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

    void initialize();

    void clear();
    void refresh();

    [[nodiscard]] bool draw_pixel(int x, int y, DisplayColor color);

    void show_diagnostic_pattern();

private:
    Inkplate& inkplate;
};

} // namespace memento
