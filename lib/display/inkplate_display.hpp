#pragma once

#include <Inkplate.h>

namespace memento
{

class InkplateDisplay
{
public:
    explicit InkplateDisplay(Inkplate& inkplate);

    void initialize();

    bool init_sd_card();
    void sleep_sd_card();

private:
    Inkplate& inkplate;
};

} // namespace memento
