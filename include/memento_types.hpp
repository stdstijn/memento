#pragma once

#include <cstdint>

namespace memento
{

enum class WakeReason
{
    PowerOn,
    RtcAlarm,
    ButtonShort,
    ButtonLong,
    WatchdogReset,
    Unknown,
};

enum class ApplicationMode
{
    Cycle,
    Portal,
    SleepOnly,
};

enum class ButtonAction
{
    Short,
    Long,
    None,
};

} // namespace memento
