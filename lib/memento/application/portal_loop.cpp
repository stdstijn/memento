#include "portal_loop.hpp"
#include "button_manager.hpp"
#include "captive_portal.hpp"
#include "portal_routes.hpp"
#include "portal_session.hpp"
#include "power_manager.hpp"
#include "status_led.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "PortalLoop";

constexpr std::uint32_t portal_loop_delay_milliseconds = 10;

// Blue breathing says the portal is up; the long-press blue it follows is the same colour.
constexpr LedColor portal_color{0, 0, 64};
constexpr std::uint32_t portal_breath_milliseconds = 4000;

} // namespace

PortalLoop::PortalLoop(
    CaptivePortal& captive_portal,
    PortalRoutes& portal_routes,
    StatusLed& status_led,
    ButtonManager& button_manager,
    PowerManager& power_manager)
    : captive_portal(captive_portal),
      portal_routes(portal_routes),
      status_led(status_led),
      button_manager(button_manager),
      power_manager(power_manager)
{
}

void PortalLoop::serve()
{
    status_led.breathe(portal_color, portal_breath_milliseconds);

    const std::uint32_t session_start_milliseconds = millis();
    PortalExitReason exit_reason = PortalExitReason::None;

    while (exit_reason == PortalExitReason::None)
    {
        if (!power_manager.feed_watchdog())
        {
            ESP_LOGE(tag, "portal ending: watchdog not fed");
            break;
        }

        captive_portal.handle();
        delay(portal_loop_delay_milliseconds);

        // Any press ends the session; sampling it waits for a debounced release.
        ButtonAction button = ButtonAction::None;
        if (button_manager.is_pressed())
        {
            button = button_manager.classify_press(button_manager.sample_press_duration());
        }

        exit_reason = portal_exit_reason(
            millis(),
            session_start_milliseconds,
            captive_portal.last_request_milliseconds(),
            button,
            portal_routes.finish_request());
    }

    // A watchdog that could not be fed already logged why; there is no exit reason to add.
    if (exit_reason != PortalExitReason::None)
    {
        ESP_LOGI(tag, "portal exit: %s", exit_reason.c_str());
    }

    status_led.show(led_dark);

    captive_portal.stop();
}

} // namespace memento
