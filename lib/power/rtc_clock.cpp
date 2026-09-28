#include "rtc_clock.hpp"

namespace memento
{

RtcClock::RtcClock()
{
}

std::uint32_t RtcClock::get_epoch() const
{
    // TODO: Read from PCF85063A
    return 0;
}

void RtcClock::set_alarm_epoch(std::uint32_t epoch)
{
    // TODO: Set alarm in PCF85063A
}

void RtcClock::arm_interval_alarm(std::uint32_t interval_sec)
{
    // TODO: Set interval-based alarm
}

void RtcClock::clear_alarm_flag()
{
    // TODO: Clear alarm flag in PCF85063A
}

} // namespace memento
