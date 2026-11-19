#pragma once

#include "memento_types.hpp"

#include <cstdint>

namespace memento
{

class PowerManager;
class ButtonManager;
class RTCManager;
class StateStore;
class ImageManager;
class ImageCollection;
class ImageDirectory;
class CaptivePortal;
class BatteryMonitor;
class SDCardManager;
class InkplateDisplay;

class MementoApplication
{
public:
    MementoApplication(
        InkplateDisplay& display,
        SDCardManager& sd_card_manager,
        PowerManager& power_manager,
        ButtonManager& button_manager,
        RTCManager& rtc_clock,
        StateStore& state_store,
        ImageDirectory& image_directory,
        ImageCollection& image_collection,
        ImageManager& image_manager,
        CaptivePortal& captive_portal,
        BatteryMonitor& battery_monitor);

    // Performs all necessary initialization.
    // Handles display init, SD card, and peripheral setup.
    void setup();

    // Executes one complete wake cycle.
    // The device enters deep sleep before this can run a second time.
    void run();

private:
    [[nodiscard]] ApplicationMode decide_mode();

    // Puts the board's IO expander, and with it the SD card supply, back into its sleep state.
    void power_down_after_reset();

    // Loads the saved state and takes its interval as the next sleep interval.
    FrameState load_frame_state();

    void run_cycle();
    void run_portal();

    void run_hardware_diagnostics();

    // The only function allowed to enter deep sleep.
    [[noreturn]] void go_to_sleep(std::uint32_t interval_seconds);

    InkplateDisplay& display;
    SDCardManager& sd_card_manager;
    PowerManager& power_manager;
    ButtonManager& button_manager;
    RTCManager& rtc_clock;
    StateStore& state_store;
    ImageDirectory& image_directory;
    ImageCollection& image_collection;
    ImageManager& image_manager;
    CaptivePortal& captive_portal;
    BatteryMonitor& battery_monitor;

    WakeReason wake_reason;
    ButtonAction button_action;
    ApplicationMode application_mode;

    std::uint32_t sleep_interval_seconds;
    bool cycle_watchdog_armed;
};

} // namespace memento
