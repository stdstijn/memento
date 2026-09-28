#pragma once

#include <cstdint>

namespace memento
{

class BatteryMonitor
{
public:
    BatteryMonitor();

    // Reads raw battery voltage in millivolts
    [[nodiscard]] std::uint32_t read_voltage_mv() const;

    // Estimates battery percentage from voltage (0-100)
    [[nodiscard]] std::uint8_t estimate_percent(std::uint32_t voltage_mv) const;

private:
    // TODO: ADC pin and lookup table for Li-ion discharge curve
};

} // namespace memento
