#pragma once

namespace memento
{

// Which build runs, the firmware with its embedded page; filled in at build time by build_info.py.
struct BuildInfo
{
    // `git describe --tags --always --dirty`, or "unknown" without git.
    const char* version;
    // UTC, to the minute.
    const char* build_time;
    const char* build_host;
};

[[nodiscard]] BuildInfo build_info();

} // namespace memento
