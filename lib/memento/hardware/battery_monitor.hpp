#pragma once

#include <cstdint>

class Inkplate;

namespace memento
{

class BatteryMonitor
{
public:
    explicit BatteryMonitor(Inkplate& inkplate);

    // Reads raw battery voltage in millivolts
    [[nodiscard]] std::uint32_t read_voltage_mv() const;

    // Provisional linear estimate (0-100); not calibrated for battery status decisions.
    [[nodiscard]] std::uint8_t estimate_percent(std::uint32_t milivolt) const;

private:
    Inkplate& inkplate;
};

} // namespace memento
