#pragma once

#include "battery_monitor.hpp"
#include "button_manager.hpp"
#include "captive_portal.hpp"
#include "error_policy.hpp"
#include "image_collection.hpp"
#include "image_directory.hpp"
#include "image_manager.hpp"
#include "inkplate_display.hpp"
#include "memento_types.hpp"
#include "portal_routes.hpp"
#include "power_manager.hpp"
#include "problem_log.hpp"
#include "rtc_manager.hpp"
#include "sd_card_manager.hpp"
#include "state_store.hpp"
#include "status_led.hpp"
#include "wake_policy.hpp"

#include <Inkplate.h>

#include <cstdint>

namespace memento
{

class MementoApplication
{
public:
    MementoApplication();

    // Performs all necessary initialization.
    // Handles display init, SD card, and peripheral setup.
    void setup();

    // Executes one complete wake cycle.
    // The device enters deep sleep before this can run a second time.
    [[noreturn]] void run();

private:
    // Loads the saved state and takes its interval as the next sleep interval.
    FrameState load_frame_state();

    void follow_button(std::uint32_t press_start_milliseconds);
    [[nodiscard]] ButtonAction follow_press(std::uint32_t press_start_milliseconds);

    // A power-on sleeps the saved interval instead of the default (reads_saved_interval).
    void load_saved_interval();
    void keep_planned_wake();

    void run_cycle();
    void run_portal();

    void run_cycle_after_portal();

    // A photo picked in the portal that cannot be shown is dropped and saved, so one broken file
    // does not fail every later wake. The rest of the state stays as it was.
    void drop_failed_pick(FrameState& state);

    void signal_battery_hold();

    // Saves when this firmware was installed through the portal, for the page's Details; only with
    // a set clock.
    void record_install();

    // The only function allowed to enter deep sleep.
    [[noreturn]] void go_to_sleep(std::uint32_t interval_seconds);

    // Members are constructed in this order; each one only uses members declared above it.
    Inkplate inkplate;
    SDCardManager sd_card_manager;
    StateStore state_store;
    InkplateDisplay display;
    PowerManager power_manager;
    ButtonManager button_manager;
    StatusLed status_led;
    ProblemLog problems;
    ImageCollection image_collection;
    ImageDirectory image_directory;
    ImageManager image_manager;
    CaptivePortal captive_portal;
    BatteryMonitor battery_monitor;
    RTCManager rtc_manager;

    // The problem an earlier wake recorded, as the portal shows it.
    FrameProblem earlier_problem;
    PortalRoutes portal_routes;

    WakeReason wake_reason;
    ButtonAction button_action;
    ApplicationMode application_mode;

    std::uint32_t sleep_interval_seconds;
    bool cycle_watchdog_armed;
};

} // namespace memento
