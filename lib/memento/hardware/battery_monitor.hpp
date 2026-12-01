#pragma once

#include <etl/optional.h>

#include <cstdint>

class Inkplate;

namespace memento
{

// Needs `Inkplate::begin()` first: the I2C expander that switches the divider is set up there.
class BatteryMonitor
{
public:
    explicit BatteryMonitor(Inkplate& inkplate);

    // State of charge (0-100); empty without a battery (see battery_percent).
    [[nodiscard]] etl::optional<std::uint8_t> read_percent() const;

    // The battery voltage in millivolts, averaged over several readings; 0 when a reading failed.
    // Read before a refresh or Wi-Fi, whose load pulls the voltage down.
    [[nodiscard]] std::uint32_t read_voltage_mv() const;

private:
    [[nodiscard]] std::uint32_t read_once_mv() const;

    Inkplate& inkplate;
};

} // namespace memento
