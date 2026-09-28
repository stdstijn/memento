#pragma once

#include "memento_types.hpp"

#include <cstdint>

namespace memento
{

class PowerManager;
class ButtonManager;
class RtcClock;
class StateStore;
class ImageManager;
class CaptivePortal;
class InkplateDisplay;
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
        RtcClock& rtc_clock,
        StateStore& state_store,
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

    void run_cycle();
    void run_portal();

    // The only function allowed to enter deep sleep.
    // An epoch of 0 leaves the currently configured alarm unchanged.
    [[noreturn]] void go_to_sleep(std::uint32_t next_alarm_epoch);

    InkplateDisplay& display;
    SDCardManager& sd_card_manager;
    PowerManager& power_manager;
    ButtonManager& button_manager;
    RtcClock& rtc_clock;
    StateStore& state_store;
    ImageManager& image_manager;
    CaptivePortal& captive_portal;
    BatteryMonitor& battery_monitor;

    WakeReason wake_reason;
    ApplicationMode application_mode;
};

} // namespace memento
