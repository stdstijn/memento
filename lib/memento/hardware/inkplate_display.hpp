#pragma once

#include <Inkplate.h>

namespace memento
{

class InkplateDisplay
{
public:
    explicit InkplateDisplay(Inkplate& inkplate);

    void initialize();

    void show_diagnostic_pattern();

private:
    Inkplate& inkplate;
};

} // namespace memento
