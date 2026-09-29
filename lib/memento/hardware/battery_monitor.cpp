#include "battery_monitor.hpp"

#include <Arduino.h>
#include <Inkplate.h>

#include <cmath>

namespace memento
{

namespace
{

constexpr char tag[] = "Battery";

constexpr double minimum_voltage = 0.0;
constexpr double maximum_voltage = 5.0;
constexpr double milivolts_per_volt = 1000.0;
constexpr double rounding_offset = 0.5;

constexpr std::uint32_t empty_milivolt = 3000;
constexpr std::uint32_t full_milivolt = 4200;
constexpr std::uint8_t empty_percent = 0;
constexpr std::uint8_t full_percent = 100;

} // namespace

BatteryMonitor::BatteryMonitor(Inkplate& inkplate)
    : inkplate(inkplate)
{
}

std::uint32_t BatteryMonitor::read_voltage_mv() const
{
    const double voltage = inkplate.readBattery();

    if (!std::isfinite(voltage) || voltage < minimum_voltage || voltage > maximum_voltage)
    {
        ESP_LOGE(tag, "invalid voltage reading: %.3f V", voltage);
        return 0;
    }

    const std::uint32_t milivolt =
        static_cast<std::uint32_t>(voltage * milivolts_per_volt + rounding_offset);

    ESP_LOGD(tag, "battery voltage %u mV", milivolt);

    return milivolt;
}

std::uint8_t BatteryMonitor::estimate_percent(std::uint32_t milivolt) const
{
    // TODO: Replace this linear approximation with a calibrated Li-ion discharge curve.
    if (milivolt < empty_milivolt)
    {
        return empty_percent;
    }
    if (milivolt > full_milivolt)
    {
        return full_percent;
    }

    return static_cast<std::uint8_t>(
        (milivolt - empty_milivolt) * full_percent / (full_milivolt - empty_milivolt));
}

} // namespace memento
