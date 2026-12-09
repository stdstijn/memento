#include "memento_application.hpp"
#include "quiet_hours.hpp"
#include "wake_policy.hpp"

#include "build_info.hpp"
#include "collection_state.hpp"
#include "install_record.hpp"
#include "portal_loop.hpp"
#include "portal_session.hpp"
#include "wifi_credentials_file.hpp"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <etl/array.h>

#include <cstddef>
#include <cstdlib>
#include <ctime>
#include <limits>

namespace memento
{

namespace
{

constexpr char tag[] = "App";

constexpr std::uint32_t cycle_watchdog_timeout_milliseconds = 120000;

// The long press is reported after 5 s while the button is still held.
constexpr std::uint32_t portal_release_timeout_milliseconds = 10000;

// A button held while going to sleep would wake the chip at once, so sleep waits this long for
// the release; a button held longer (stuck) leaves only the timer wake.
constexpr std::uint32_t sleep_release_timeout_milliseconds = 60000;

// "2026-11-28 21:40:12 UTC" and the terminator.
constexpr std::size_t clock_text_capacity = 24;

constexpr std::uint32_t seconds_per_hour = 3600;
constexpr std::uint32_t seconds_per_minute = 60;

// Status LED: low levels, because the light sits next to a photo. Timer wakes stay dark. Blue and
// green may look dim at 3.3 V; the colours are a first guess until the LED is seen in the case.
// Amber says the battery hold refused a button press; the photo already carries the charge note.
// White fading out answers a tap, and the first boot of a new firmware: the frame is on and does
// nothing else. A power-on stays dark.
constexpr LedColor held_color{48, 48, 48};
constexpr LedColor long_press_color{0, 0, 64};
constexpr LedColor short_press_color{0, 64, 0};
constexpr LedColor hold_color{64, 24, 0};
constexpr std::uint32_t short_press_fade_milliseconds = 1000;
constexpr std::uint32_t tap_fade_milliseconds = 1000;
constexpr std::uint32_t hold_fade_milliseconds = 2000;

// Drawn over the photo when the hold starts, so the frame still shows a photo while it waits.
constexpr char charge_note[] = "Please charge";

// The saved hold flag, kept through deep sleep so a press can tell at once that the frame is in the
// battery hold. Updated whenever the state is loaded or saved; Off after a power loss, when the
// cycle decides from the card's flag as before.
RTC_DATA_ATTR constinit BatteryHold remembered_hold = BatteryHold::Off;

// What is left until `threshold_milliseconds` after the app started, 0 once it has passed.
std::uint32_t milliseconds_left(std::uint32_t threshold_milliseconds)
{
    const std::uint32_t now_milliseconds = millis();
    if (now_milliseconds >= threshold_milliseconds)
    {
        return 0;
    }

    return threshold_milliseconds - now_milliseconds;
}

BatteryHold saved_hold(const FrameState& state)
{
    if (state.low_battery_hold)
    {
        return BatteryHold::On;
    }

    return BatteryHold::Off;
}

// "2026-11-28 21:40:12 UTC" for a time in UTC seconds.
etl::array<char, clock_text_capacity> utc_text(std::time_t epoch)
{
    std::tm utc{};
    gmtime_r(&epoch, &utc);

    etl::array<char, clock_text_capacity> text{};
    std::strftime(text.data(), text.size(), "%Y-%m-%d %H:%M:%S UTC", &utc);
    return text;
}

void log_battery(etl::optional<std::uint8_t> battery_percent, BatteryHold hold)
{
    if (!battery_percent.has_value())
    {
        ESP_LOGI(tag, "battery: no reading, no hold (USB only?)");
        return;
    }

    if (hold == BatteryHold::On)
    {
        ESP_LOGI(tag, "battery %u%%, hold on", static_cast<unsigned>(battery_percent.value()));
    }
    else
    {
        ESP_LOGI(tag, "battery %u%%, hold off", static_cast<unsigned>(battery_percent.value()));
    }
}

void log_heap(const char* moment)
{
    ESP_LOGI(
        tag,
        "%s: free heap %u lowest %u largest block %u PSRAM %u",
        moment,
        static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
        static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
        static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
        static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
}

// The RTC's time at every wake, so a serial session shows whether it kept time through sleep. The
// portal sets it from the phone (PortalRoutes::set_clock); the quiet hours read it.
void log_clock(RTCManager& rtc_manager)
{
    if (!rtc_manager.is_set())
    {
        ESP_LOGI(tag, "RTC not set");
        return;
    }

    ESP_LOGI(tag, "RTC time %s", utc_text(rtc_manager.get_epoch()).data());
}

// When the running firmware was installed through the portal, next to the version in the boot
// line. Its first boot still finds the previous install: this one is saved before its first sleep.
void log_install()
{
    InstallRecord install_record;
    const etl::optional<std::uint32_t> installed_epoch =
        install_record.installed_epoch_of(build_info().version);
    if (!installed_epoch.has_value())
    {
        ESP_LOGI(tag, "firmware not installed through the portal (or its time not saved)");
        return;
    }

    ESP_LOGI(tag, "firmware installed through the portal at %s", utc_text(*installed_epoch).data());
}

// The saved interval, stretched past the quiet hours (sleep_seconds_for); logs the local time the
// stretch is based on, which is the on-board check of the time-zone conversion.
std::uint32_t planned_sleep_seconds(const FrameState& state, RTCManager& rtc_manager)
{
    etl::optional<std::time_t> utc_now;
    if (rtc_manager.is_set())
    {
        utc_now = rtc_manager.get_epoch();
    }

    const std::uint32_t sleep_seconds = sleep_seconds_for(state, utc_now);

    if (state.quiet_start_hour == state.quiet_end_hour)
    {
        return sleep_seconds;
    }

    if (state.time_zone_rule.empty() || !utc_now)
    {
        ESP_LOGW(tag, "quiet hours ignored: no time-zone rule or the RTC is not set");
        return sleep_seconds;
    }

    const std::uint32_t second_of_day = local_second_of_day(*utc_now, state.time_zone_rule);

    ESP_LOGI(
        tag,
        "local time %02u:%02u by rule \"%s\"; quiet hours %u to %u; sleep %u s (interval %u s)",
        static_cast<unsigned>(second_of_day / seconds_per_hour),
        static_cast<unsigned>(second_of_day % seconds_per_hour / seconds_per_minute),
        state.time_zone_rule.c_str(),
        static_cast<unsigned>(state.quiet_start_hour),
        static_cast<unsigned>(state.quiet_end_hour),
        static_cast<unsigned>(sleep_seconds),
        static_cast<unsigned>(state.interval_seconds));

    return sleep_seconds;
}

} // namespace

MementoApplication::MementoApplication()
    : sd_card_manager(inkplate),
      state_store(sd_card_manager),
      display(inkplate),
      problems(display, status_led),
      image_directory(sd_card_manager, image_collection),
      image_manager(image_collection, display, sd_card_manager),
      battery_monitor(inkplate),
      rtc_manager(inkplate),
      earlier_problem(FrameProblem::None),
      portal_routes(
          captive_portal,
          image_collection,
          image_directory,
          state_store,
          sd_card_manager,
          battery_monitor,
          power_manager,
          rtc_manager,
          status_led,
          earlier_problem),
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

    // Before the press is sampled, so the light can say when a hold has become a long press.
    const bool led_ready = status_led.initialize();

    wake_reason = power_manager.get_wake_reason();

    // The first boot of a firmware installed through the portal leaves the photo as it is: it runs
    // as a power-on, and the tap's white fade says the new firmware runs. A problem recorded by the
    // previous firmware is dropped; it may lay out that record differently.
    if (power_manager.firmware_pending())
    {
        ESP_LOGI(tag, "new firmware: first boot (%s wake) runs as a power-on", wake_reason.c_str());
        wake_reason = WakeReason::PowerOn;
        problems.clear_recorded();
        status_led.fade_out(held_color, tap_fade_milliseconds);
    }

    // A light at once says the press was seen: amber when the frame remembers the battery hold,
    // white otherwise. The display start below takes place while it is held.
    if (wake_reason == WakeReason::Button)
    {
        if (remembered_hold == BatteryHold::On)
        {
            status_led.show(hold_color);
        }
        else
        {
            status_led.show(held_color);
        }
    }

    if (!led_ready)
    {
        ESP_LOGW(tag, "status LED unavailable; continuing without it");
    }

    ESP_LOGI(tag, "wake reason %s", wake_reason.c_str());
    log_install();

    if (problems.recorded() != FrameProblem::None)
    {
        ESP_LOGI(
            tag,
            "problem from an earlier wake: %s (%s wake)",
            problems.recorded().c_str(),
            problems.recorded_wake().c_str());
    }

    if (wake_reason == WakeReason::WatchdogReset)
    {
        ESP_LOGW(tag, "recovered from watchdog reset; skipping cycle");
    }

    // Armed before the display starts, so a hang there is covered. The press and the portal's wait
    // for the release (about 16 s at most) come out of its budget.
    cycle_watchdog_armed = power_manager.arm_watchdog(cycle_watchdog_timeout_milliseconds);

    if (!cycle_watchdog_armed)
    {
        ESP_LOGE(tag, "cannot safely start cycle without watchdog; sleeping");
        application_mode = ApplicationMode::SleepOnly;
        return;
    }

    if (!display.initialize())
    {
        ESP_LOGE(tag, "display unavailable; skipping cycle");
        application_mode = ApplicationMode::SleepOnly;
        return;
    }

    // After the display, whose initialization starts the I2C bus the RTC is on.
    log_clock(rtc_manager);

    if (wake_reason == WakeReason::Button)
    {
        follow_button();
    }

    application_mode = mode_for_wake(wake_reason, button_action);

    if (application_mode == ApplicationMode::Portal)
    {
        ESP_LOGI(tag, "portal: waiting for release");

        if (!button_manager.wait_for_release(portal_release_timeout_milliseconds))
        {
            ESP_LOGW(tag, "portal skipped: button still held");
            application_mode = ApplicationMode::SleepOnly;
        }
    }

    // A chip reset leaves the IO expander as it was, so the SD card may still be powered from an
    // interrupted wake. Display initialization switches it off, which is all a wake with nothing
    // to do needs, except a power-on, which reads the saved interval.
    if (application_mode == ApplicationMode::SleepOnly && !reads_saved_interval(wake_reason))
    {
        return;
    }

    if (!sd_card_manager.initialize())
    {
        ESP_LOGE(tag, "SD card unavailable; persistence and images will not work");
    }
}

void MementoApplication::run()
{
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
            if (wake_reason == WakeReason::Button)
            {
                keep_planned_wake();
            }
            else
            {
                load_saved_interval();
            }
            break;
        }
    }

    problems.show(wake_reason);

    go_to_sleep(sleep_interval_seconds);
}

FrameState MementoApplication::load_frame_state()
{
    FrameState state = state_store.load();
    remembered_hold = saved_hold(state);

    if (state.interval_seconds == 0)
    {
        ESP_LOGW(tag, "saved interval is zero; using default %u s", default_interval_seconds);
        state.interval_seconds = default_interval_seconds;
    }

    sleep_interval_seconds = planned_sleep_seconds(state, rtc_manager);

    return state;
}

void MementoApplication::load_saved_interval()
{
    // In sleep-only mode the card is only set up on a power-on, so no card means no saved interval.
    if (!sd_card_manager.is_initialized())
    {
        return;
    }

    load_frame_state();
    ESP_LOGI(tag, "power-on: sleeping the saved interval of %u s", sleep_interval_seconds);
}

// A frame already in the battery hold refuses a new photo and the portal, so a press there keeps
// the light amber instead of climbing the ladder, and stays None, which only sleeps. Only then is
// the battery read: a frame charged back to the hold's end turns white and climbs the ladder.
void MementoApplication::follow_button()
{
    if (remembered_hold == BatteryHold::On)
    {
        if (battery_hold_after(BatteryHold::On, battery_monitor.read_percent()) == BatteryHold::On)
        {
            ESP_LOGI(tag, "press refused: battery hold (%u ms after start)", millis());
            signal_battery_hold();
            return;
        }

        // Only the RTC copy: the card's flag clears at the next saved cycle.
        remembered_hold = BatteryHold::Off;
        status_led.show(held_color);
    }

    button_action = follow_press();
}

// The light follows the press: white while held, green once letting go shows the next photo, blue
// once it starts the portal. A tap and a short press get a soft confirmation at the release; blue
// stays until the portal starts. Hold times count from the app's start, the earliest moment the
// frame can count; the boot before it is not counted.
ButtonAction MementoApplication::follow_press()
{
    // A tap is usually over before the frame first checks the button.
    if (!button_manager.is_pressed())
    {
        status_led.fade_out(held_color, tap_fade_milliseconds);
        ESP_LOGI(tag, "released before the first check -> Tap");
        return ButtonAction::Tap;
    }

    const etl::optional<std::uint32_t> tap_release =
        button_manager.wait_for_release(milliseconds_left(short_press_milliseconds));
    if (tap_release.has_value())
    {
        status_led.fade_out(held_color, tap_fade_milliseconds);
        ESP_LOGI(tag, "released %u ms after start -> Tap", tap_release.value());
        return ButtonAction::Tap;
    }

    status_led.show(short_press_color);

    const etl::optional<std::uint32_t> short_release =
        button_manager.wait_for_release(milliseconds_left(long_press_milliseconds));
    if (short_release.has_value())
    {
        status_led.fade_out(short_press_color, short_press_fade_milliseconds);
        ESP_LOGI(tag, "released %u ms after start -> Short", short_release.value());
        return ButtonAction::Short;
    }

    status_led.show(long_press_color);
    ESP_LOGI(tag, "held %u ms after start -> Long", long_press_milliseconds);
    return ButtonAction::Long;
}

// A button wake without a cycle, such as a tap, sleeps what is left of the timer, so checking the
// frame does not put off the next photo. A cycle, by the timer or the button, starts it again.
void MementoApplication::keep_planned_wake()
{
    sleep_interval_seconds = remaining_sleep_seconds(power_manager.seconds_until_planned_wake());
    ESP_LOGI(tag, "button wake without a cycle: sleeping the %u s left", sleep_interval_seconds);
}

void MementoApplication::run_cycle()
{
    ESP_LOGD(tag, "cycle start");

    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cycle skipped: SD unavailable");
        problems.record(FrameProblem::CardUnreadable, wake_reason);
        return;
    }

#ifdef MEMENTO_WATCHDOG_TEST
    // Test-only build: hang before any SD write so the cycle watchdog must reset the chip.
    constexpr std::uint32_t watchdog_test_delay_milliseconds = 1000;
    ESP_LOGW(tag, "watchdog test: hanging until the watchdog resets the chip");
    while (true)
    {
        delay(watchdog_test_delay_milliseconds);
    }
#endif

    FrameState state = load_frame_state();

    // Read before any refresh, which would pull the voltage down.
    const etl::optional<std::uint8_t> battery_percent = battery_monitor.read_percent();
    const BatteryHold saved = saved_hold(state);
    const BatteryHold hold = battery_hold_after(saved, battery_percent);

    log_battery(battery_percent, hold);

    // The photo with the charge note is already on the panel; a refresh would only drain the
    // battery further. Checked again after the normal interval.
    if (saved == BatteryHold::On && hold == BatteryHold::On)
    {
        ESP_LOGI(tag, "cycle skipped: battery hold");
        signal_battery_hold();
        return;
    }

    if (!image_directory.load())
    {
        ESP_LOGE(tag, "cycle skipped: images could not be listed");
        problems.record(FrameProblem::CardUnreadable, wake_reason);
        return;
    }

    // The card just listed fine, so an earlier "unreadable" no longer holds.
    if (problems.recorded() == FrameProblem::CardUnreadable)
    {
        problems.clear_recorded();
    }

    if (image_collection.count() == 0)
    {
        ESP_LOGW(tag, "cycle skipped: no images");

        // A refresh takes about 30 s, so only show the message when someone pressed the button.
        if (wake_reason == WakeReason::Button)
        {
            // The portal is the way to add photos, so name the network it will start.
            const WifiCredentials credentials = load_wifi_credentials(sd_card_manager);
            const etl::array empty_collection_message{
                "No photos yet.",
                "Hold the button until blue,",
                "then join Wi-Fi:",
                credentials.ssid.c_str(),
                "and browse to",
                "memento.home.arpa",
            };

            display.show_message(empty_collection_message);
            problems.forget_panel_message();
        }

        return;
    }
    if (reconcile_collection(state, image_collection))
    {
        ESP_LOGI(tag, "collection changed; shuffle progress reset");
    }

    FrameState candidate = state;
    candidate.low_battery_hold = hold == BatteryHold::On;

    const char* note = "";
    if (hold == BatteryHold::On)
    {
        note = charge_note;
    }

    const ImageEntry* entry = image_manager.get_next_image(candidate);

    if (!entry)
    {
        ESP_LOGE(tag, "cycle skipped: no image selected");
        return;
    }

    ESP_LOGI(tag, "selected photo %s", entry->id.c_str());

    if (!image_manager.display_image(*entry, note))
    {
        ESP_LOGE(
            tag,
            "photo %s failed; visible image and saved progress unchanged",
            entry->id.c_str());
        problems.record(FrameProblem::PhotoUnreadable, wake_reason);
        drop_failed_pick(state);
        return;
    }

    problems.forget_panel_message();

    if (!state_store.save(candidate))
    {
        ESP_LOGE(tag, "photo refreshed but state save failed; a later cycle may repeat");
        return;
    }

    remembered_hold = saved_hold(candidate);
    problems.clear_recorded();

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
    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "portal skipped: SD unavailable");
        problems.record(FrameProblem::PortalNoCard, wake_reason);
        return;
    }

    const FrameState state = load_frame_state();

    // Wi-Fi would drain a battery that is already low, so the portal waits for the charge.
    const BatteryHold hold = battery_hold_after(saved_hold(state), battery_monitor.read_percent());
    if (hold == BatteryHold::On)
    {
        ESP_LOGI(tag, "portal refused: battery hold");
        signal_battery_hold();
        return;
    }

    if (!image_directory.remove_temp_files())
    {
        ESP_LOGE(tag, "portal skipped: stale upload files could not be checked");
        problems.record(FrameProblem::PortalNoCard, wake_reason);
        return;
    }

    if (!image_directory.load())
    {
        ESP_LOGE(tag, "portal skipped: images could not be listed");
        problems.record(FrameProblem::PortalNoCard, wake_reason);
        return;
    }

    ESP_LOGI(tag, "portal: %u images", static_cast<unsigned>(image_collection.count()));
    log_heap("portal");

    if (!power_manager.arm_restart_backstop(portal_backstop_milliseconds))
    {
        ESP_LOGE(tag, "portal skipped: restart backstop unavailable");
        problems.record(FrameProblem::PortalNoWifi, wake_reason);
        return;
    }

    const WifiCredentials credentials = load_wifi_credentials(sd_card_manager);

    if (!captive_portal.start(credentials.ssid.c_str(), credentials.password.c_str()))
    {
        ESP_LOGE(tag, "portal skipped: access point unavailable");
        captive_portal.stop();
        problems.record(FrameProblem::PortalNoWifi, wake_reason);
        return;
    }

    // A portal that did start answers the earlier "could not start", and its card listed fine, so
    // neither may show up in the earlier problem.
    if (problems.recorded() == FrameProblem::PortalNoCard ||
        problems.recorded() == FrameProblem::PortalNoWifi ||
        problems.recorded() == FrameProblem::CardUnreadable)
    {
        problems.clear_recorded();
    }

    earlier_problem = problems.recorded();

    portal_routes.register_routes();
    log_heap("portal started");

    PortalLoop loop(captive_portal, portal_routes, status_led, button_manager, power_manager);

    loop.serve();

    log_heap("portal stopped");

    // The new firmware is set to boot; a restart starts it at once. Deep sleep would keep RTC
    // memory, which the new firmware may lay out differently.
    if (portal_routes.finish_request() == FinishRequest::FirmwareUpdated)
    {
        status_led.turn_off();
        sd_card_manager.sleep();
        ESP_LOGI(tag, "restarting into the new firmware");
        power_manager.restart();
    }

    // The page may have changed the interval; the sleep after the portal uses the saved one.
    load_frame_state();

    if (portal_routes.finish_request() == FinishRequest::ShowPhoto)
    {
        run_cycle_after_portal();
    }
}

// Show now: the page saved the photo as the Show next pick, so a normal cycle shows it. The
// watchdog armed at wake was fed by the portal loop; one more feed gives the cycle its full time.
void MementoApplication::run_cycle_after_portal()
{
    if (!power_manager.feed_watchdog())
    {
        ESP_LOGE(tag, "cycle after portal skipped: watchdog not fed");
        return;
    }

    ESP_LOGI(tag, "running cycle after portal");
    run_cycle();
}

void MementoApplication::drop_failed_pick(FrameState& state)
{
    if (state.next_image_id.empty())
    {
        return;
    }

    state.next_image_id.clear();

    if (!state_store.save(state))
    {
        ESP_LOGE(tag, "picked photo failed and the pick could not be cleared");
        return;
    }

    ESP_LOGI(tag, "picked photo failed; pick cleared, the shuffle continues next time");
}

// A button press while the hold is on does nothing but this amber fade; timer wakes stay dark.
void MementoApplication::signal_battery_hold()
{
    if (wake_reason == WakeReason::Button)
    {
        status_led.fade_out(hold_color, hold_fade_milliseconds);
    }
}

void MementoApplication::record_install()
{
    if (!rtc_manager.is_set())
    {
        ESP_LOGW(tag, "install time not saved: clock not set");
        return;
    }

    // A failure logs itself; Details then shows no install time.
    InstallRecord install_record;
    static_cast<void>(install_record.save(build_info().version, rtc_manager.get_epoch()));
}

[[noreturn]] void MementoApplication::go_to_sleep(std::uint32_t interval_seconds)
{
#ifdef MEMENTO_CYCLE_TEST_INTERVAL_SECONDS
    // Test-only build: a short timer wake makes timer-driven cycles observable.
    static_assert(
        MEMENTO_CYCLE_TEST_INTERVAL_SECONDS > std::numeric_limits<std::uint32_t>::lowest(),
        "Cycle test interval must be positive");
    static_assert(
        MEMENTO_CYCLE_TEST_INTERVAL_SECONDS <= std::numeric_limits<std::uint32_t>::max(),
        "Cycle test interval must fit uint32_t");
    interval_seconds = MEMENTO_CYCLE_TEST_INTERVAL_SECONDS;
    ESP_LOGW(tag, "validation-only sleep interval override: %u s", interval_seconds);
#endif

    // A firmware installed through the portal that got this far is kept; one that crashed before
    // its first sleep is rolled back by the bootloader.
    if (power_manager.confirm_firmware())
    {
        record_install();
    }

    status_led.turn_off();
    sd_card_manager.sleep();

    ButtonWake button_wake = ButtonWake::Armed;
    if (button_manager.is_pressed())
    {
        ESP_LOGI(tag, "button held; waiting for release before sleep");

        // What is left of the cycle's time may be shorter than the wait, and a trip there would
        // reset the chip instead of sleeping. A failed feed logs itself; the wait is bounded
        // anyway.
        if (cycle_watchdog_armed)
        {
            static_cast<void>(power_manager.feed_watchdog());
        }

        if (!button_manager.wait_for_release(sleep_release_timeout_milliseconds))
        {
            button_wake = ButtonWake::TimerOnly;
        }
    }

    std::uint32_t sleep_seconds = interval_seconds;
    bool configured = power_manager.configure_wake_sources(sleep_seconds, button_wake);

    // A saved interval the timer rejects must not leave the frame asleep without its timer.
    if (!configured)
    {
        ESP_LOGE(
            tag,
            "wake configuration failed for %u s; retrying with the default %u s",
            interval_seconds,
            default_interval_seconds);

        sleep_seconds = default_interval_seconds;
        configured = power_manager.configure_wake_sources(sleep_seconds, button_wake);
    }

    if (!configured)
    {
        ESP_LOGE(tag, "wake configuration failed; entering sleep with available sources");
    }

    ESP_LOGI(tag, "entering deep sleep; timer interval=%u s", sleep_seconds);

    power_manager.enter_deep_sleep();
}

} // namespace memento
