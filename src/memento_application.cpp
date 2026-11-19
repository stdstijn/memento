#include "memento_application.hpp"
#include "memento_wake_policy.hpp"

#include "battery_monitor.hpp"
#include "button_manager.hpp"
#include "captive_portal.hpp"
#include "collection_state.hpp"
#include "image_directory.hpp"
#include "image_manager.hpp"
#include "inkplate_display.hpp"
#include "portal_session.hpp"
#include "power_manager.hpp"
#include "rtc_manager.hpp"
#include "sd_card_manager.hpp"
#include "state_store.hpp"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <etl/array.h>

#include <limits>

namespace memento
{

namespace
{

constexpr char tag[] = "App";

constexpr std::uint32_t cycle_watchdog_timeout_miliseconds = 120000;

// The long press is reported after 5 s while the button is still held.
constexpr std::uint32_t portal_release_timeout_miliseconds = 10000;

constexpr char portal_ssid[] = "Memento";
constexpr char portal_password[] = "memoment";

constexpr std::uint32_t portal_loop_delay_miliseconds = 10;

// TODO: Once the portal exists, tell the user how to add photos through it (long press and the
// Wi-Fi name) instead of naming the SD card folder.
constexpr etl::array<const char*, 3> empty_collection_message{
    "No photos yet.",
    "Copy images to",
    "/memento/images",
};

#ifdef MEMENTO_CYCLE_TEST_INTERVAL_SECONDS
static_assert(
    MEMENTO_CYCLE_TEST_INTERVAL_SECONDS > std::numeric_limits<std::uint32_t>::lowest(),
    "Cycle test interval must be positive");
static_assert(
    MEMENTO_CYCLE_TEST_INTERVAL_SECONDS <= std::numeric_limits<std::uint32_t>::max(),
    "Cycle test interval must fit uint32_t");
#endif

#ifdef MEMENTO_WATCHDOG_TEST
constexpr std::uint32_t watchdog_test_delay_miliseconds = 1000;
#endif

#ifdef MEMENTO_HARDWARE_POC
constexpr std::uint32_t diagnostic_interval_seconds = 60;
constexpr std::uint32_t diagnostic_watchdog_timeout_miliseconds = 120000;
#endif

void log_heap(const char* moment)
{
    ESP_LOGI(
        tag,
        "%s: free heap %u largest block %u PSRAM %u",
        moment,
        static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
        static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
        static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
}

} // namespace

MementoApplication::MementoApplication(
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
    BatteryMonitor& battery_monitor)
    : display(display),
      sd_card_manager(sd_card_manager),
      power_manager(power_manager),
      button_manager(button_manager),
      rtc_clock(rtc_clock),
      state_store(state_store),
      image_directory(image_directory),
      image_collection(image_collection),
      image_manager(image_manager),
      captive_portal(captive_portal),
      battery_monitor(battery_monitor),
      wake_reason(WakeReason::Unknown),
      button_action(ButtonAction::None),
      application_mode(ApplicationMode::SleepOnly),
      sleep_interval_seconds(default_interval_seconds),
      cycle_watchdog_armed(false)
{
}

void MementoApplication::setup()
{
    button_manager.initialize();

    wake_reason = power_manager.get_wake_reason();

    if (wake_reason == WakeReason::Button)
    {
        button_action = button_manager.classify_press(button_manager.sample_press_duration());
    }

    ESP_LOGI(tag, "wake reason %s", wake_reason.c_str());

#ifndef MEMENTO_HARDWARE_POC
    application_mode = decide_mode();

    if (application_mode == ApplicationMode::SleepOnly)
    {
        if (wake_reason == WakeReason::WatchdogReset || wake_reason == WakeReason::Unknown)
        {
            power_down_after_reset();
        }

        return;
    }

    if (application_mode == ApplicationMode::Portal)
    {
        ESP_LOGI(tag, "portal: waiting for release");

        if (!button_manager.wait_for_release(portal_release_timeout_miliseconds))
        {
            ESP_LOGW(tag, "portal skipped: button still held");
            application_mode = ApplicationMode::SleepOnly;
            return;
        }
    }

    cycle_watchdog_armed = power_manager.arm_watchdog(cycle_watchdog_timeout_miliseconds);

    if (!cycle_watchdog_armed)
    {
        ESP_LOGE(tag, "cannot safely start cycle without watchdog; sleeping");
        application_mode = ApplicationMode::SleepOnly;
        return;
    }
#endif

    if (!display.initialize())
    {
        ESP_LOGE(tag, "display unavailable; skipping cycle");
        application_mode = ApplicationMode::SleepOnly;
        return;
    }

    if (!sd_card_manager.initialize())
    {
        ESP_LOGE(tag, "SD card unavailable; persistence and images will not work");
    }
}

void MementoApplication::run()
{
#ifdef MEMENTO_HARDWARE_POC
    run_hardware_diagnostics();
    go_to_sleep(diagnostic_interval_seconds);
#endif

    ESP_LOGI(tag, "running mode %s", application_mode.c_str());

    switch (application_mode)
    {
        case ApplicationMode::Cycle:
        {
            run_cycle();
            break;
        }
        case ApplicationMode::Portal:
        {
            run_portal();
            break;
        }
        case ApplicationMode::SleepOnly:
        {
            break;
        }
    }

    go_to_sleep(sleep_interval_seconds);
}

ApplicationMode MementoApplication::decide_mode()
{
    if (wake_reason == WakeReason::WatchdogReset)
    {
        ESP_LOGW(tag, "recovered from watchdog reset; skipping cycle");
    }

    return mode_for_wake(wake_reason, button_action);
}

void MementoApplication::power_down_after_reset()
{
    // A chip reset does not reset the IO expander, so the SD card may still be powered from the
    // interrupted wake; the display's initialization ends by switching the card off.
    cycle_watchdog_armed = power_manager.arm_watchdog(cycle_watchdog_timeout_miliseconds);

    if (!cycle_watchdog_armed)
    {
        ESP_LOGE(tag, "SD power-down skipped: no watchdog");
        return;
    }

    if (!display.initialize())
    {
        ESP_LOGE(tag, "SD power-down skipped: display unavailable");
        return;
    }

    ESP_LOGI(tag, "SD powered down after %s wake", wake_reason.c_str());
}

FrameState MementoApplication::load_frame_state()
{
    FrameState state = state_store.load();

    if (state.interval_seconds == 0)
    {
        ESP_LOGW(tag, "saved interval is zero; using default %u s", default_interval_seconds);
        state.interval_seconds = default_interval_seconds;
    }

    sleep_interval_seconds = state.interval_seconds;

    return state;
}

void MementoApplication::run_cycle()
{
    ESP_LOGD(tag, "cycle start");

    // TODO: Apply calibrated battery hysteresis to the persisted low_battery_hold flag.
    // While holding, show a charge message once and use a recheck interval without photo refresh.
    // TODO: Replace the temporary BMP loader with the agreed display-ready pixel format;
    // keep conversion/dithering in image preparation and, later, portal uploads.

    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cycle skipped: SD unavailable");
        return;
    }

#ifdef MEMENTO_WATCHDOG_TEST
    // Test-only build: hang before any SD write so the cycle watchdog must reset the chip.
    ESP_LOGW(tag, "watchdog test: hanging until the watchdog resets the chip");
    while (true)
    {
        delay(watchdog_test_delay_miliseconds);
    }
#endif

    FrameState state = load_frame_state();
#ifdef MEMENTO_CYCLE_TEST_INTERVAL_SECONDS
    sleep_interval_seconds = MEMENTO_CYCLE_TEST_INTERVAL_SECONDS;
    ESP_LOGW(tag, "validation-only sleep interval override: %u s", sleep_interval_seconds);
#endif

    ESP_LOGI(tag, "battery hold policy disabled");

    if (!image_directory.load())
    {
        ESP_LOGE(tag, "cycle skipped: images could not be listed");
        return;
    }
    if (image_collection.count() == 0)
    {
        ESP_LOGW(tag, "cycle skipped: no images");

        // A refresh takes about 30 s, so only show the message when someone pressed the button.
        if (wake_reason == WakeReason::Button)
        {
            display.show_message(empty_collection_message);
        }

        return;
    }
    if (reconcile_collection(state, image_collection))
    {
        ESP_LOGI(tag, "collection changed; shuffle progress reset");
    }

    FrameState candidate = state;
    const ImageEntry* entry = image_manager.get_next_image(candidate);

    if (!entry)
    {
        ESP_LOGE(tag, "cycle skipped: no image selected");
        return;
    }

    ESP_LOGI(tag, "selected photo %s", entry->id.c_str());

    if (!image_manager.display_image(*entry))
    {
        ESP_LOGE(
            tag,
            "photo %s failed; visible image and saved progress unchanged",
            entry->id.c_str());
        return;
    }
    if (!state_store.save(candidate))
    {
        ESP_LOGE(tag, "photo refreshed but state save failed; a later cycle may repeat");
        return;
    }

    ESP_LOGI(
        tag,
        "cycle saved: image=%s shown=%u/%u interval=%u s",
        candidate.current_image_id.c_str(),
        static_cast<unsigned>(candidate.shown_images.count()),
        static_cast<unsigned>(image_collection.count()),
        candidate.interval_seconds);
}

void MementoApplication::run_portal()
{
    // TODO: Wire uploads, previews, deletion and interval settings. Write or delete the display
    // image file, then update the shuffle state and collection fingerprint and save it.

    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "portal skipped: SD unavailable");
        return;
    }

    load_frame_state();
    log_heap("portal");

    if (!power_manager.arm_restart_backstop(portal_backstop_milliseconds))
    {
        ESP_LOGE(tag, "portal skipped: restart backstop unavailable");
        return;
    }

    if (!captive_portal.start(portal_ssid, portal_password))
    {
        ESP_LOGE(tag, "portal skipped: access point unavailable");
        captive_portal.stop();
        return;
    }

    log_heap("portal started");

#ifdef MEMENTO_WATCHDOG_TEST
    // Test-only build: hang with the AP up so the watchdog must reset the chip.
    ESP_LOGW(tag, "watchdog test: hanging until the watchdog resets the chip");
    while (true)
    {
        delay(watchdog_test_delay_miliseconds);
    }
#endif

#ifdef MEMENTO_PORTAL_BACKSTOP_TEST
    ESP_LOGW(
        tag,
        "backstop test: exit checks disabled; only the restart backstop ends the session");
#endif

    const std::uint32_t session_start_miliseconds = millis();
    PortalExitReason exit_reason = PortalExitReason::None;

    while (exit_reason == PortalExitReason::None)
    {
        if (!power_manager.feed_watchdog())
        {
            ESP_LOGE(tag, "portal ending: watchdog not fed");
            break;
        }

        captive_portal.handle();
        delay(portal_loop_delay_miliseconds);

#ifdef MEMENTO_PORTAL_BACKSTOP_TEST
        // Test-only build: the watchdog is still fed, so only the backstop can end the session.
        continue;
#endif

        // Any press ends the session; sampling it waits for a debounced release.
        ButtonAction button = ButtonAction::None;
        if (button_manager.is_pressed())
        {
            button = button_manager.classify_press(button_manager.sample_press_duration());
        }

        exit_reason = portal_exit_reason(
            millis(),
            session_start_miliseconds,
            captive_portal.last_request_milliseconds(),
            button);
    }

    ESP_LOGI(tag, "portal exit: %s", exit_reason.c_str());

    captive_portal.stop();
    log_heap("portal stopped");
}

void MementoApplication::run_hardware_diagnostics()
{
#ifdef MEMENTO_HARDWARE_POC
    ESP_LOGI(tag, "hardware POC; wake=%s", wake_reason.c_str());

    if (wake_reason == WakeReason::Button)
    {
        ESP_LOGI(tag, "button action=%s (duration after boot only)", button_action.c_str());
    }

    const std::uint32_t voltage_mv = battery_monitor.read_voltage_mv();
    ESP_LOGI(tag, "battery=%u mV (percentage not calibrated)", voltage_mv);

    if (rtc_clock.is_set())
    {
        ESP_LOGI(tag, "external RTC epoch=%u (not used for interval wake)", rtc_clock.get_epoch());
    }
    else
    {
        ESP_LOGW(tag, "external RTC unset; portal time sync deferred");
    }

    if (sd_card_manager.is_initialized())
    {
        FsFile root = sd_card_manager.get_filesystem().open("/");

        if (!root || !root.isDirectory())
        {
            ESP_LOGW(tag, "SD mounted but root directory cannot be read");
        }
        else
        {
            ESP_LOGI(tag, "SD root directory readable");
        }

        root.close();
    }

    if (wake_reason == WakeReason::PowerOn || wake_reason == WakeReason::Button)
    {
        if (power_manager.arm_watchdog(diagnostic_watchdog_timeout_miliseconds))
        {
            display.show_diagnostic_pattern();
            if (!power_manager.disarm_watchdog())
            {
                ESP_LOGE(tag, "watchdog remained active");
            }
        }
        else
        {
            ESP_LOGW(tag, "display refresh without dedicated task watchdog");
            display.show_diagnostic_pattern();
        }
    }
#endif
}

[[noreturn]] void MementoApplication::go_to_sleep(std::uint32_t interval_seconds)
{
#if defined(MEMENTO_CYCLE_TEST_INTERVAL_SECONDS) && !defined(MEMENTO_HARDWARE_POC)
    interval_seconds = MEMENTO_CYCLE_TEST_INTERVAL_SECONDS;
#endif

    sd_card_manager.sleep();

    const bool button_released = !button_manager.is_pressed();
    const bool configured = power_manager.configure_wake_sources(interval_seconds, button_released);

    if (!configured)
    {
        ESP_LOGE(tag, "wake configuration failed; entering sleep with available sources");
    }

    if (cycle_watchdog_armed)
    {
        if (!power_manager.disarm_watchdog())
        {
            ESP_LOGE(tag, "cycle watchdog could not be disarmed");
        }

        cycle_watchdog_armed = false;
    }

    ESP_LOGI(tag, "entering deep sleep; requested timer interval=%u s", interval_seconds);

    power_manager.enter_deep_sleep();
}

} // namespace memento
