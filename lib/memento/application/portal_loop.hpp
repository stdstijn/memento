#pragma once

#include "status_led.hpp"

#include <cstdint>

namespace memento
{

class ButtonManager;
class CaptivePortal;
class PortalRoutes;
class PowerManager;

// Blue breathing says the portal is up; the long-press blue it follows is the same colour.
inline constexpr LedColor portal_color{0, 0, 64};
inline constexpr std::uint32_t portal_breath_milliseconds = 4000;

// Serves the portal until it should end: a button press, the page's Done or Show now, or the idle
// or total time limit. It keeps the task watchdog fed. When it ends, the status LED is dark and
// the portal is stopped.
class PortalLoop
{
public:
    PortalLoop(
        CaptivePortal& captive_portal,
        PortalRoutes& portal_routes,
        StatusLed& status_led,
        ButtonManager& button_manager,
        PowerManager& power_manager);

    // Returns when the session ended; the reason is logged. A watchdog that cannot be fed ends it
    // too, with the reason in the log of the failed feed.
    void serve();

private:
    CaptivePortal& captive_portal;
    PortalRoutes& portal_routes;
    StatusLed& status_led;
    ButtonManager& button_manager;
    PowerManager& power_manager;
};

} // namespace memento
