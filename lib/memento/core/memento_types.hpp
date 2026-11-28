#pragma once

#include <etl/bitset.h>
#include <etl/enum_type.h>
#include <etl/string.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

inline constexpr std::uint32_t default_interval_seconds = 6 * 60 * 60;

inline constexpr std::size_t max_image_id_length = 16;
inline constexpr std::size_t max_images = 1000;

using ImageId = etl::string<max_image_id_length>;

using ShownImages = etl::bitset<max_images>;

struct FrameState
{
    // The photo currently onb display.
    ImageId current_image_id;
    // The photo the next cycle shows instead of drawing one; empty when none was picked.
    ImageId next_image_id;

    ShownImages shown_images;

    std::uint32_t interval_seconds = default_interval_seconds;
    std::uint32_t sequence_number = 0;
    std::uint32_t collection_fingerprint = 0;

    bool low_battery_hold = false;
};

struct WakeReason
{
    enum enum_type
    {
        PowerOn,
        Timer,
        Button,
        WatchdogReset,
        Unknown,
    };

    ETL_DECLARE_ENUM_TYPE(WakeReason, std::uint8_t)
    ETL_ENUM_TYPE(PowerOn, "PowerOn")
    ETL_ENUM_TYPE(Timer, "Timer")
    ETL_ENUM_TYPE(Button, "Button")
    ETL_ENUM_TYPE(WatchdogReset, "WatchdogReset")
    ETL_ENUM_TYPE(Unknown, "Unknown")
    ETL_END_ENUM_TYPE
};

struct ApplicationMode
{
    enum enum_type
    {
        Cycle,
        Portal,
        SleepOnly,
    };

    ETL_DECLARE_ENUM_TYPE(ApplicationMode, std::uint8_t)
    ETL_ENUM_TYPE(Cycle, "Cycle")
    ETL_ENUM_TYPE(Portal, "Portal")
    ETL_ENUM_TYPE(SleepOnly, "SleepOnly")
    ETL_END_ENUM_TYPE
};

struct ButtonAction
{
    enum enum_type
    {
        Short,
        Long,
        None,
    };

    ETL_DECLARE_ENUM_TYPE(ButtonAction, std::uint8_t)
    ETL_ENUM_TYPE(Short, "Short")
    ETL_ENUM_TYPE(Long, "Long")
    ETL_ENUM_TYPE(None, "None")
    ETL_END_ENUM_TYPE
};

} // namespace memento
