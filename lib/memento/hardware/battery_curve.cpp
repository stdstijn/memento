#include "battery_curve.hpp"

#include <etl/array.h>

namespace memento
{

namespace
{

struct DischargePoint
{
    std::uint32_t millivolt;
    std::uint8_t percent;
};

// A typical resting curve for a single LiPo cell, lowest first. Placeholder until the frame's own
// readings are compared against a multimeter over a full discharge.
constexpr etl::array discharge_curve{
    DischargePoint{3300, 0},
    DischargePoint{3600, 5},
    DischargePoint{3690, 10},
    DischargePoint{3710, 15},
    DischargePoint{3730, 20},
    DischargePoint{3770, 30},
    DischargePoint{3800, 40},
    DischargePoint{3840, 50},
    DischargePoint{3870, 60},
    DischargePoint{3950, 70},
    DischargePoint{4020, 80},
    DischargePoint{4110, 90},
    DischargePoint{4200, 100},
};

// Interpolation divides by the step between points and must never fall as the voltage rises.
constexpr bool rises_strictly()
{
    for (std::size_t index = 1; index < discharge_curve.size(); ++index)
    {
        const bool voltage_rises =
            discharge_curve[index].millivolt > discharge_curve[index - 1].millivolt;
        const bool percent_rises =
            discharge_curve[index].percent > discharge_curve[index - 1].percent;

        if (!voltage_rises || !percent_rises)
        {
            return false;
        }
    }
    return true;
}

static_assert(rises_strictly(), "discharge_curve must rise strictly in voltage and percent");

// A cell's protection cuts off well above this, so a lower reading is not a battery.
constexpr std::uint32_t lowest_battery_millivolt = 2500;

std::uint8_t interpolate(DischargePoint low, DischargePoint high, std::uint32_t millivolt)
{
    const std::uint32_t span_millivolt = high.millivolt - low.millivolt;
    const std::uint32_t span_percent = high.percent - low.percent;

    return static_cast<std::uint8_t>(
        low.percent + (millivolt - low.millivolt) * span_percent / span_millivolt);
}

} // namespace

etl::optional<std::uint8_t> battery_percent(std::uint32_t millivolt)
{
    if (millivolt < lowest_battery_millivolt)
    {
        return etl::nullopt;
    }
    if (millivolt <= discharge_curve.front().millivolt)
    {
        return discharge_curve.front().percent;
    }

    for (std::size_t index = 1; index < discharge_curve.size(); ++index)
    {
        if (millivolt < discharge_curve[index].millivolt)
        {
            return interpolate(discharge_curve[index - 1], discharge_curve[index], millivolt);
        }
    }

    return discharge_curve.back().percent;
}

} // namespace memento
