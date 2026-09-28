#include "captive_portal.hpp"

namespace memento
{

CaptivePortal::CaptivePortal()
{
}

void CaptivePortal::start()
{
    // TODO: Initialize WiFi AP, start webserver
}

void CaptivePortal::stop()
{
    // TODO: Stop webserver, turn off WiFi AP
}

bool CaptivePortal::is_inactive(std::uint32_t timeout_ms) const
{
    // TODO: Check time since last HTTP request
    return false;
}

bool CaptivePortal::is_past_hard_deadline() const
{
    // TODO: Check absolute deadline
    return false;
}

} // namespace memento
