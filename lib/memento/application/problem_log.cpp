#include "problem_log.hpp"
#include "inkplate_display.hpp"
#include "status_led.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "ProblemLog";

constexpr LedColor problem_color{64, 0, 0};
constexpr std::uint32_t problem_blink_milliseconds = 1000;

struct RecordedProblem
{
    FrameProblem problem;
    WakeReason wake_reason;

    // The problem the panel shows right now, so pressing again does not redraw it.
    FrameProblem on_panel;
};

// RTC_DATA_ATTR keeps the value through deep sleep, not through a power loss, and probably not
// through a chip reset either (esp_attr.h contrasts it with RTC_NOINIT_ATTR). constinit only makes
// the initial value a compile-time constant.
RTC_DATA_ATTR constinit RecordedProblem recorded_problem{
    .problem = FrameProblem::None,
    .wake_reason = WakeReason::PowerOn,
    .on_panel = FrameProblem::None,
};

} // namespace

ProblemLog::ProblemLog(InkplateDisplay& display, StatusLed& status_led)
    : display(display),
      status_led(status_led),
      problem(FrameProblem::None)
{
}

void ProblemLog::record(FrameProblem occurred, WakeReason wake_reason)
{
    problem = occurred;

    recorded_problem.problem = occurred;
    recorded_problem.wake_reason = wake_reason;

    ESP_LOGW(tag, "problem recorded: %s", occurred.c_str());
}

void ProblemLog::clear_recorded()
{
    if (recorded_problem.problem == FrameProblem::None)
    {
        return;
    }

    recorded_problem.problem = FrameProblem::None;

    ESP_LOGI(tag, "recorded problem cleared");
}

FrameProblem ProblemLog::recorded() const
{
    return recorded_problem.problem;
}

WakeReason ProblemLog::recorded_wake() const
{
    return recorded_problem.wake_reason;
}

void ProblemLog::forget_panel_message()
{
    recorded_problem.on_panel = FrameProblem::None;
}

void ProblemLog::show(WakeReason wake_reason)
{
    if (problem == FrameProblem::None)
    {
        return;
    }

    if (!should_show_problem(problem, wake_reason, recorded_problem.on_panel))
    {
        ESP_LOGI(tag, "problem %s not shown on the panel", problem.c_str());
        return;
    }

    ESP_LOGI(tag, "showing problem %s on the panel", problem.c_str());

    // Blinks through the refresh, which takes about 30 s, until the frame sleeps.
    status_led.blink(problem_color, problem_blink_milliseconds);
    display.show_message(problem_lines(problem));
    recorded_problem.on_panel = problem;
}

} // namespace memento
