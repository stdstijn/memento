#pragma once

#include "memento_types.hpp"

#include <cstdint>

namespace memento
{

class RtcClock
{
public:
    RtcClock();

    // Gets current Unix epoch time from RTC
    [[nodiscard]] std::uint32_t get_epoch() const;

    // Sets an alarm to trigger at the given epoch
    void set_alarm_epoch(std::uint32_t epoch);

    // Sets an interval alarm (e.g., every N seconds)
    void arm_interval_alarm(std::uint32_t interval_sec);

    // Clears the alarm flag
    void clear_alarm_flag();

private:
    // TODO: Wrap PCF85063A via I2C
};

} // namespace memento
