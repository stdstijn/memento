#pragma once

#include <Inkplate.h>

namespace memento
{

class InkplateDisplay
{
public:
    explicit InkplateDisplay(Inkplate& inkplate);

    void initialize();

private:
    Inkplate& inkplate;
};

} // namespace memento
