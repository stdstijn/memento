#pragma once

#include "battery_monitor.hpp"
#include "button_manager.hpp"
#include "captive_portal.hpp"
#include "image_collection.hpp"
#include "image_directory.hpp"
#include "image_manager.hpp"
#include "inkplate_display.hpp"
#include "memento_types.hpp"
#include "power_manager.hpp"
#include "sd_card_manager.hpp"
#include "state_store.hpp"

#include <Inkplate.h>
#include <etl/optional.h>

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

    void run_cycle();
    void run_portal();
    void register_portal_routes();

    // Sends the sorted ids as a JSON array in chunks, so the list needs no buffer of its own.
    void serve_image_list();

    // Reports the round as the next cycle will see it, so the state is reconciled with the
    // collection first; nothing is saved.
    void serve_status();

    // Sends one display BMP in segment-sized writes, feeding the watchdog per write, because the
    // library's stream send has no hook and a slow client could outlast the watchdog.
    void serve_image_file();

    // Counts the free clusters and logs how long that took; nullopt when the card reports an error.
    [[nodiscard]] etl::optional<std::uint64_t> measure_sd_free_bytes();

    // The only function allowed to enter deep sleep.
    [[noreturn]] void go_to_sleep(std::uint32_t interval_seconds);

    // Members are constructed in this order; each one only uses members declared above it.
    Inkplate inkplate;
    SDCardManager sd_card_manager;
    StateStore state_store;
    InkplateDisplay display;
    PowerManager power_manager;
    ButtonManager button_manager;
    ImageCollection image_collection;
    ImageDirectory image_directory;
    ImageManager image_manager;
    CaptivePortal captive_portal;
    BatteryMonitor battery_monitor;

    WakeReason wake_reason;
    ButtonAction button_action;
    ApplicationMode application_mode;

    std::uint32_t sleep_interval_seconds;
    bool cycle_watchdog_armed;
};

} // namespace memento
