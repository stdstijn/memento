#pragma once

#include <cstdint>

class Inkplate;

namespace memento
{

class RTCManager
{
public:
    explicit RTCManager(Inkplate& inkplate);

    // False when the clock was never set, lost power or its oscillator stopped (time unreliable).
    [[nodiscard]] bool is_set() const;

    [[nodiscard]] std::uint32_t get_epoch() const;
    void set_epoch(std::uint32_t epoch);

    // RTC alarm support is reserved for future calendar-aware scheduling
    [[nodiscard]] bool set_alarm_epoch(std::uint32_t epoch);

    void clear_alarm_flag();

private:
    [[nodiscard]] bool oscillator_stopped() const;

    Inkplate& inkplate;
};

} // namespace memento
