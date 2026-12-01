#include "memento_application.hpp"
#include "quiet_hours.hpp"
#include "wake_policy.hpp"

#include "collection_state.hpp"
#include "portal_session.hpp"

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

// The long press is reported after 2.5 s while the button is still held.
constexpr std::uint32_t portal_release_timeout_milliseconds = 10000;

// A button held while going to sleep would wake the chip at once, so sleep waits this long for
// the release; a button held longer (stuck) leaves only the timer wake.
constexpr std::uint32_t sleep_release_timeout_milliseconds = 60000;

constexpr char portal_ssid[] = "Memento";
constexpr char portal_password[] = "memoment";

constexpr char wifi_file_path[] = "/memento/wifi.txt";
// Two lines of at most 32 and 63 characters fit with room for CRLF and a byte-order mark; a
// larger file is invalid and is not read.
constexpr std::size_t wifi_file_max_bytes = 128;

constexpr std::uint32_t portal_loop_delay_milliseconds = 10;

// "2026-11-28 21:40:12 UTC" and the terminator.
constexpr std::size_t clock_text_capacity = 24;

constexpr std::uint32_t seconds_per_hour = 3600;
constexpr std::uint32_t seconds_per_minute = 60;

// Status LED: low levels, because the light sits next to a photo. Timer wakes stay dark. Blue and
// green may look dim at 3.3 V; the colours are a first guess until the LED is seen in the case.
// Amber says the battery hold refused a button press; the photo already carries the charge note.
constexpr LedColor held_color{48, 48, 48};
constexpr LedColor long_press_color{0, 0, 64};
constexpr LedColor short_press_color{0, 64, 0};
constexpr LedColor portal_color{0, 0, 64};
constexpr LedColor problem_color{64, 0, 0};
constexpr LedColor hold_color{64, 24, 0};
constexpr std::uint32_t short_press_fade_milliseconds = 1000;
constexpr std::uint32_t portal_breath_milliseconds = 4000;
constexpr std::uint32_t problem_blink_milliseconds = 1000;
constexpr std::uint32_t hold_fade_milliseconds = 2000;

// Drawn over the photo when the hold starts, so the frame still shows a photo while it waits.
constexpr char charge_note[] = "Please charge";

struct RecordedProblem
{
    FrameProblem problem;
    WakeReason wake_reason;

    // The problem the panel shows right now, so pressing again does not redraw it.
    FrameProblem on_panel;
};

// RTC_DATA_ATTR keeps the value through deep sleep, not through a power loss, and probably not
// through a chip reset either (esp_attr.h contrasts it with RTC_NOINIT_ATTR). constinit only makes
// the initial value a compile-time constant.
RTC_DATA_ATTR constinit RecordedProblem recorded_problem{
    .problem = FrameProblem::None,
    .wake_reason = WakeReason::PowerOn,
    .on_panel = FrameProblem::None,
};

BatteryHold saved_hold(const FrameState& state)
{
    if (state.low_battery_hold)
    {
        return BatteryHold::On;
    }
    return BatteryHold::Off;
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

    const std::time_t epoch = rtc_manager.get_epoch();
    std::tm utc{};
    gmtime_r(&epoch, &utc);

    etl::array<char, clock_text_capacity> text{};
    std::strftime(text.data(), text.size(), "%Y-%m-%d %H:%M:%S UTC", &utc);
    ESP_LOGI(tag, "RTC time %s", text.data());
}

// The local time of day in seconds, by the POSIX rule. TZ is set only for this conversion: the
// Inkplate library's RTC epoch functions convert through it, so everywhere else it stays unset and
// the RTC keeps UTC.
std::uint32_t local_second_of_day(std::time_t utc, const TimeZoneRule& rule)
{
    setenv("TZ", rule.c_str(), 1);
    tzset();
    std::tm local{};
    localtime_r(&utc, &local);
    unsetenv("TZ");
    tzset();

    return static_cast<std::uint32_t>(local.tm_hour) * seconds_per_hour +
           static_cast<std::uint32_t>(local.tm_min) * seconds_per_minute +
           static_cast<std::uint32_t>(local.tm_sec);
}

// The saved interval, stretched past the quiet hours when it would end inside them. Without quiet
// hours, a rule or a set RTC the interval stays as it is.
std::uint32_t sleep_seconds_for(const FrameState& state, RTCManager& rtc_manager)
{
    if (state.quiet_start_hour == state.quiet_end_hour)
    {
        return state.interval_seconds;
    }

    if (state.time_zone_rule.empty() || !rtc_manager.is_set())
    {
        ESP_LOGW(tag, "quiet hours ignored: no time-zone rule or the RTC is not set");
        return state.interval_seconds;
    }

    const std::uint32_t second_of_day =
        local_second_of_day(rtc_manager.get_epoch(), state.time_zone_rule);
    const std::uint32_t sleep_seconds = quiet_sleep_seconds(
        second_of_day,
        state.interval_seconds,
        QuietHours{state.quiet_start_hour, state.quiet_end_hour});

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
          earlier_problem),
      wake_reason(WakeReason::Unknown),
      button_action(ButtonAction::None),
      application_mode(ApplicationMode::SleepOnly),
      problem(FrameProblem::None),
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

    if (wake_reason == WakeReason::Button)
    {
        status_led.show(held_color);
        button_action = button_manager.classify_press(button_manager.sample_press_duration());

        // Blue at the threshold says "let go now"; a short press only gets a soft confirmation.
        if (button_action == ButtonAction::Long)
        {
            status_led.show(long_press_color);
        }
        else
        {
            status_led.fade_out(short_press_color, short_press_fade_milliseconds);
        }
    }

    if (!led_ready)
    {
        ESP_LOGW(tag, "status LED unavailable; continuing without it");
    }

    ESP_LOGI(tag, "wake reason %s", wake_reason.c_str());

    if (recorded_problem.problem != FrameProblem::None)
    {
        ESP_LOGI(
            tag,
            "problem from an earlier wake: %s (%s wake)",
            recorded_problem.problem.c_str(),
            recorded_problem.wake_reason.c_str());
    }

    if (wake_reason == WakeReason::WatchdogReset)
    {
        ESP_LOGW(tag, "recovered from watchdog reset; skipping cycle");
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

    // Armed after the LED and button setup and the press sample, whose waits are all bounded (about
    // 13 s at most), so the cycle gets nearly its whole budget.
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
            load_saved_interval();
            break;
        }
    }

    show_problem();

    go_to_sleep(sleep_interval_seconds);
}

FrameState MementoApplication::load_frame_state()
{
    FrameState state = state_store.load();

    if (state.interval_seconds == 0)
    {
        ESP_LOGW(tag, "saved interval is zero; using default %u s", default_interval_seconds);
        state.interval_seconds = default_interval_seconds;
    }

    sleep_interval_seconds = sleep_seconds_for(state, rtc_manager);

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

void MementoApplication::run_cycle()
{
    ESP_LOGD(tag, "cycle start");

    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cycle skipped: SD unavailable");
        record_problem(FrameProblem::CardUnreadable);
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
        record_problem(FrameProblem::CardUnreadable);
        return;
    }

    // The card just listed fine, so an earlier "unreadable" no longer holds.
    if (recorded_problem.problem == FrameProblem::CardUnreadable)
    {
        clear_recorded_problem();
    }

    if (image_collection.count() == 0)
    {
        ESP_LOGW(tag, "cycle skipped: no images");

        // A refresh takes about 30 s, so only show the message when someone pressed the button.
        if (wake_reason == WakeReason::Button)
        {
            // The portal is the way to add photos, so name the network it will start.
            const WifiCredentials credentials = load_wifi_credentials();
            const etl::array empty_collection_message{
                "No photos yet.",
                "Hold the button 3 s,",
                "then join Wi-Fi:",
                credentials.ssid.c_str(),
                "and browse to",
                "memento.home.arpa",
            };

            display.show_message(empty_collection_message);
            recorded_problem.on_panel = FrameProblem::None;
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
        record_problem(FrameProblem::PhotoUnreadable);
        drop_failed_pick(state);
        return;
    }

    recorded_problem.on_panel = FrameProblem::None;

    if (!state_store.save(candidate))
    {
        ESP_LOGE(tag, "photo refreshed but state save failed; a later cycle may repeat");
        return;
    }

    clear_recorded_problem();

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
        record_problem(FrameProblem::PortalNoCard);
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
        record_problem(FrameProblem::PortalNoCard);
        return;
    }

    if (!image_directory.load())
    {
        ESP_LOGE(tag, "portal skipped: images could not be listed");
        record_problem(FrameProblem::PortalNoCard);
        return;
    }

    ESP_LOGI(tag, "portal: %u images", static_cast<unsigned>(image_collection.count()));
    log_heap("portal");

    if (!power_manager.arm_restart_backstop(portal_backstop_milliseconds))
    {
        ESP_LOGE(tag, "portal skipped: restart backstop unavailable");
        record_problem(FrameProblem::PortalNoWifi);
        return;
    }

    const WifiCredentials credentials = load_wifi_credentials();

    if (!captive_portal.start(credentials.ssid.c_str(), credentials.password.c_str()))
    {
        ESP_LOGE(tag, "portal skipped: access point unavailable");
        captive_portal.stop();
        record_problem(FrameProblem::PortalNoWifi);
        return;
    }

    // A portal that did start answers the earlier "could not start", and its card listed fine, so
    // neither may show up in the earlier problem.
    if (recorded_problem.problem == FrameProblem::PortalNoCard ||
        recorded_problem.problem == FrameProblem::PortalNoWifi ||
        recorded_problem.problem == FrameProblem::CardUnreadable)
    {
        clear_recorded_problem();
    }

    earlier_problem = recorded_problem.problem;

    portal_routes.register_routes();
    log_heap("portal started");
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
    log_heap("portal stopped");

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

void MementoApplication::record_problem(FrameProblem occurred)
{
    problem = occurred;

    recorded_problem.problem = occurred;
    recorded_problem.wake_reason = wake_reason;

    ESP_LOGW(tag, "problem recorded: %s", occurred.c_str());
}

void MementoApplication::clear_recorded_problem()
{
    if (recorded_problem.problem == FrameProblem::None)
    {
        return;
    }

    recorded_problem.problem = FrameProblem::None;

    ESP_LOGI(tag, "recorded problem cleared");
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

void MementoApplication::show_problem()
{
    if (problem == FrameProblem::None)
    {
        return;
    }

    if (!should_show_problem(problem, wake_reason, recorded_problem.on_panel))
    {
        ESP_LOGI(tag, "problem %s not shown on the panel", problem.c_str());
        return;
    }

    ESP_LOGI(tag, "showing problem %s on the panel", problem.c_str());

    // Blinks through the refresh, which takes about 30 s, until the frame sleeps.
    status_led.blink(problem_color, problem_blink_milliseconds);
    display.show_message(problem_lines(problem));
    recorded_problem.on_panel = problem;
}

WifiCredentials MementoApplication::load_wifi_credentials()
{
    WifiCredentials defaults;
    defaults.ssid.assign(portal_ssid);
    defaults.password.assign(portal_password);

    if (!sd_card_manager.get_filesystem().exists(wifi_file_path))
    {
        ESP_LOGI(tag, "wifi.txt missing; using default");
        return defaults;
    }

    FsFile file = sd_card_manager.get_filesystem().open(wifi_file_path, O_RDONLY);
    etl::array<char, wifi_file_max_bytes> buffer{};
    int bytes_read = -1;

    if (file && file.size() <= buffer.size())
    {
        bytes_read = file.read(buffer.data(), buffer.size());
    }
    file.close();

    if (bytes_read < 0)
    {
        ESP_LOGW(tag, "wifi.txt invalid; using default");
        return defaults;
    }

    const etl::optional<WifiCredentials> parsed = parse_wifi_credentials(
        etl::string_view{buffer.data(), static_cast<std::size_t>(bytes_read)});

    if (!parsed)
    {
        ESP_LOGW(tag, "wifi.txt invalid; using default");
        return defaults;
    }

    ESP_LOGI(tag, "using credentials from %s (SSID %s)", wifi_file_path, parsed->ssid.c_str());
    return *parsed;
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

    bool configured = power_manager.configure_wake_sources(interval_seconds, button_wake);

    // A failed timer returns before the button is set, which would leave nothing to wake the frame.
    if (!configured)
    {
        ESP_LOGE(
            tag,
            "wake configuration failed for %u s; retrying with the default %u s",
            interval_seconds,
            default_interval_seconds);

        configured = power_manager.configure_wake_sources(default_interval_seconds, button_wake);
    }

    if (!configured)
    {
        ESP_LOGE(tag, "wake configuration failed; entering sleep with available sources");
    }

    ESP_LOGI(tag, "entering deep sleep; requested timer interval=%u s", interval_seconds);

    power_manager.enter_deep_sleep();
}

} // namespace memento
