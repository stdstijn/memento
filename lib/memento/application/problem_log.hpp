#pragma once

#include "error_policy.hpp"
#include "memento_types.hpp"

namespace memento
{

class InkplateDisplay;
class StatusLed;

// The failures the user can act on. A recorded problem lives in RTC memory, so it survives deep
// sleep but not a power loss; it is kept, with the wake it happened in, until a later photo cycle
// succeeds or the portal can start again. Each wake also holds its own problem, which is the one
// drawn on the panel when error_policy says so.
class ProblemLog
{
public:
    ProblemLog(InkplateDisplay& display, StatusLed& status_led);

    // Records the problem of this wake and keeps it for the next ones.
    void record(FrameProblem occurred, WakeReason wake_reason);

    // Forgets the recorded problem; the one of this wake stays.
    void clear_recorded();

    // The problem an earlier wake recorded, or None.
    [[nodiscard]] FrameProblem recorded() const;

    // The wake that recorded it.
    [[nodiscard]] WakeReason recorded_wake() const;

    // The panel no longer shows a problem message: a photo or another message replaced it.
    void forget_panel_message();

    // Shows the problem of this wake on the panel when error_policy says so.
    void show(WakeReason wake_reason);

private:
    InkplateDisplay& display;
    StatusLed& status_led;

    // The problem this wake ran into; None when it went well.
    FrameProblem problem;
};

} // namespace memento
