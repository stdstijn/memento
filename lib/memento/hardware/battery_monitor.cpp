#include "battery_monitor.hpp"

namespace memento
{

BatteryMonitor::BatteryMonitor()
{
}

std::uint32_t BatteryMonitor::read_voltage_mv() const
{
    // TODO: Read ADC pin for battery voltage
    return 0;
}

std::uint8_t BatteryMonitor::estimate_percent(std::uint32_t voltage_mv) const
{
    // TODO: Use lookup table for Li-ion discharge curve
    // For now, simple linear approximation
    if (voltage_mv < 3000)
        return 0;
    if (voltage_mv > 4200)
        return 100;

    return static_cast<std::uint8_t>((voltage_mv - 3000) * 100 / 1200);
}

} // namespace memento
