#pragma once

#include <cstdint>
#include <string>

namespace memento
{

struct FrameState
{
    std::string current_image_id;

    std::uint32_t interval_seconds = 6 * 3600;
    std::uint32_t sequence_number = 0;

    bool low_battery_hold = false;
};

} // namespace memento
