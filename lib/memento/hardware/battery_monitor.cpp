#include "battery_monitor.hpp"

#include "battery_curve.hpp"

#include <Arduino.h>
#include <Inkplate.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Battery";

constexpr double maximum_voltage = 5.0;
constexpr double milivolts_per_volt = 1000.0;
constexpr double rounding_offset = 0.5;

// One reading is a single ADC sample; averaging keeps the noise from flipping the low-battery hold,
// whose start and end are only about 60 mV apart. Each reading switches the divider on and waits
// 5 ms, so 16 take roughly 100 ms (unmeasured).
constexpr std::uint32_t readings_per_measurement = 16;

} // namespace

BatteryMonitor::BatteryMonitor(Inkplate& inkplate)
    : inkplate(inkplate)
{
}

etl::optional<std::uint8_t> BatteryMonitor::read_percent() const
{
    return battery_percent(read_voltage_mv());
}

std::uint32_t BatteryMonitor::read_voltage_mv() const
{
    std::uint32_t total_milivolt = 0;
    std::uint32_t good_readings = 0;

    // A failed reading is left out, so one glitch cannot read as "no battery" and end a hold.
    for (std::uint32_t reading = 0; reading < readings_per_measurement; ++reading)
    {
        const std::uint32_t milivolt = read_once_mv();

        if (milivolt != 0)
        {
            total_milivolt += milivolt;
            ++good_readings;
        }
    }

    if (good_readings == 0)
    {
        return 0;
    }

    const std::uint32_t milivolt = total_milivolt / good_readings;

    ESP_LOGD(tag, "battery voltage %u mV", milivolt);

    return milivolt;
}

std::uint32_t BatteryMonitor::read_once_mv() const
{
    const double voltage = inkplate.readBattery();

    // The library returns the ADC reading doubled, so it is always finite and never negative; only
    // a value past what a LiPo can reach says the reading is faulty.
    if (voltage > maximum_voltage)
    {
        ESP_LOGE(tag, "invalid voltage reading: %.3f V", voltage);
        return 0;
    }

    return static_cast<std::uint32_t>(voltage * milivolts_per_volt + rounding_offset);
}

} // namespace memento
