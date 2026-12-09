#pragma once

#include <etl/optional.h>

#include <cstdint>

namespace memento
{

class ButtonManager
{
public:
    ButtonManager();

    void initialize();

    // Returns true if button is currently pressed
    [[nodiscard]] bool is_pressed() const;

    // Measures the observed press until a debounced release, at most `limit_milliseconds`.
    [[nodiscard]] std::uint32_t sample_press_duration(std::uint32_t limit_milliseconds);

    // Waits for a debounced release; returns when it began (`millis()`), or nothing when the button
    // is still held at the timeout.
    [[nodiscard]] etl::optional<std::uint32_t> wait_for_release(std::uint32_t timeout_milliseconds);

private:
    // Returns when a debounced release started, or nothing when the button is still held once
    // `timeout_milliseconds` passed since `start_milliseconds`. The timeout is only checked while
    // pressed, so a release that starts just before it still completes its debounce.
    [[nodiscard]] etl::optional<std::uint32_t> wait_for_debounced_release(
        std::uint32_t start_milliseconds,
        std::uint32_t timeout_milliseconds) const;
};

} // namespace memento
