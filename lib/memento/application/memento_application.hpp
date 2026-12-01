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
#include "rtc_manager.hpp"
#include "sd_card_manager.hpp"
#include "state_store.hpp"
#include "status_led.hpp"
#include "wifi_credentials.hpp"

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
    void run();

private:
    [[nodiscard]] ApplicationMode decide_mode();

    // Loads the saved state and takes its interval as the next sleep interval.
    FrameState load_frame_state();

    // A power-on sleeps the saved interval instead of the default (reads_saved_interval).
    void load_saved_interval();

    void run_cycle();
    void run_portal();

    void run_cycle_after_portal();

    void signal_battery_hold();

    // Remembers a failure the user can act on, with the wake it happened in, until a later photo
    // cycle succeeds. It is kept in RTC memory, so it survives deep sleep but not a power loss.
    void record_problem(FrameProblem occurred);
    void clear_recorded_problem();

    // A photo picked in the portal that cannot be shown is dropped and saved, so one broken file
    // does not fail every later wake. The rest of the state stays as it was.
    void drop_failed_pick(FrameState& state);

    // Shows the problem of this wake on the panel when error_policy says so.
    void show_problem();

    // Reads /memento/wifi.txt; falls back to the firmware defaults when it is missing,
    // unreadable, too large or invalid, so the portal always starts.
    [[nodiscard]] WifiCredentials load_wifi_credentials();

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

    // The problem this wake ran into; None when it went well.
    FrameProblem problem;

    std::uint32_t sleep_interval_seconds;
    bool cycle_watchdog_armed;
};

} // namespace memento
