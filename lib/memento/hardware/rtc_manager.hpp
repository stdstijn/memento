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

    // Meaningless until is_set(); every caller checks that first, so it is not read twice.
    [[nodiscard]] std::uint32_t get_epoch() const;
    void set_epoch(std::uint32_t epoch);

private:
    [[nodiscard]] bool oscillator_stopped() const;

    Inkplate& inkplate;
};

} // namespace memento
