#include "memento_application.hpp"
#include "memento_wake_policy.hpp"

#include "collection_state.hpp"
#include "portal_session.hpp"

#include <Arduino.h>
#include <esp_heap_caps.h>
#include <etl/array.h>
#include <etl/string.h>

#include <cstdio>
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

constexpr int http_ok = 200;
constexpr int http_internal_error = 500;
constexpr char json_content_type[] = "application/json";
constexpr char text_content_type[] = "text/plain";

// Six numbers of at most 20 digits each plus their names.
constexpr std::size_t status_capacity = 256;
// The 20 digits of the largest 64-bit number and the terminator.
constexpr std::size_t free_bytes_text_capacity = 21;

// Near one TCP segment, so a full list goes out in a few writes instead of one per id.
constexpr std::size_t image_list_chunk_capacity = 1400;
// A comma, two quotes and the closing bracket around the longest id.
constexpr std::size_t image_list_entry_capacity = max_image_id_length + 4;

// TODO: Once the portal exists, tell the user how to add photos through it (long press and the
// Wi-Fi name) instead of naming the SD card folder.
constexpr etl::array<const char*, 3> empty_collection_message{
    "No photos yet.",
    "Copy images to",
    "/memento/images",
};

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

MementoApplication::MementoApplication()
    : sd_card_manager(inkplate),
      state_store(sd_card_manager),
      display(inkplate),
      image_directory(sd_card_manager, image_collection),
      image_manager(image_collection, display, sd_card_manager),
      battery_monitor(inkplate),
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

    application_mode = decide_mode();

    if (application_mode == ApplicationMode::Portal)
    {
        ESP_LOGI(tag, "portal: waiting for release");

        if (!button_manager.wait_for_release(portal_release_timeout_miliseconds))
        {
            ESP_LOGW(tag, "portal skipped: button still held");
            application_mode = ApplicationMode::SleepOnly;
        }
    }

    cycle_watchdog_armed = power_manager.arm_watchdog(cycle_watchdog_timeout_miliseconds);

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

    // A chip reset leaves the IO expander as it was, so the SD card may still be powered from an
    // interrupted wake. Display initialization switches it off, which is all a wake with nothing
    // to do needs.
    if (application_mode == ApplicationMode::SleepOnly)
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
    constexpr std::uint32_t watchdog_test_delay_miliseconds = 1000;
    ESP_LOGW(tag, "watchdog test: hanging until the watchdog resets the chip");
    while (true)
    {
        delay(watchdog_test_delay_miliseconds);
    }
#endif

    FrameState state = load_frame_state();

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

    if (!image_directory.load())
    {
        ESP_LOGE(tag, "portal skipped: images could not be listed");
        return;
    }

    ESP_LOGI(tag, "portal: %u images", static_cast<unsigned>(image_collection.count()));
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

    register_portal_routes();
    log_heap("portal started");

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

void MementoApplication::register_portal_routes()
{
    captive_portal.on("/api/images", HTTP_GET, [this]() { serve_image_list(); });
    captive_portal.on("/api/status", HTTP_GET, [this]() { serve_status(); });
}

void MementoApplication::serve_image_list()
{
    WebServer& server = captive_portal.web_server();

    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    // The opening bracket is the first piece because send() warns about an empty body.
    server.send(http_ok, json_content_type, "[");

    etl::string<image_list_chunk_capacity> chunk;
    const ImageCollection::Entries& entries = image_collection.list();

    for (std::size_t index = 0; index < entries.size(); ++index)
    {
        if (chunk.available() < image_list_entry_capacity)
        {
            server.sendContent(chunk.c_str(), chunk.size());
            chunk.clear();
        }
        if (index > 0)
        {
            chunk += ',';
        }

        chunk += '"';
        chunk += entries[index].id;
        chunk += '"';
    }

    chunk += ']';
    server.sendContent(chunk.c_str(), chunk.size());

    ESP_LOGI(tag, "served image list (%u ids)", static_cast<unsigned>(entries.size()));
}

void MementoApplication::serve_status()
{
    FrameState state = state_store.load();
    // The return value only says whether the round was reset, which the shown count already shows.
    static_cast<void>(reconcile_collection(state, image_collection));

    const etl::optional<std::uint64_t> free_bytes = measure_sd_free_bytes();
    char free_bytes_text[free_bytes_text_capacity] = "null";
    if (free_bytes)
    {
        std::snprintf(
            free_bytes_text,
            sizeof(free_bytes_text),
            "%llu",
            static_cast<unsigned long long>(*free_bytes));
    }

    char status[status_capacity];
    const int length = std::snprintf(
        status,
        sizeof(status),
        "{\"count\":%u,\"max\":%u,\"shown\":%u,\"interval_seconds\":%u,"
        "\"battery_mv\":%u,\"sd_free_bytes\":%s}",
        static_cast<unsigned>(image_collection.count()),
        static_cast<unsigned>(max_images),
        static_cast<unsigned>(state.shown_images.count()),
        static_cast<unsigned>(state.interval_seconds),
        static_cast<unsigned>(battery_monitor.read_voltage_mv()),
        free_bytes_text);

    if (length < 0 || static_cast<std::size_t>(length) >= sizeof(status))
    {
        ESP_LOGE(tag, "status does not fit %u bytes", static_cast<unsigned>(sizeof(status)));
        captive_portal.web_server().send(
            http_internal_error,
            text_content_type,
            "status too large");
        return;
    }

    captive_portal.web_server().send(http_ok, json_content_type, status);

    ESP_LOGI(tag, "served status: %s", status);
}

etl::optional<std::uint64_t> MementoApplication::measure_sd_free_bytes()
{
    SdFat& filesystem = sd_card_manager.get_filesystem();

    const std::uint32_t started_at_milliseconds = millis();
    // Without MAINTAIN_FREE_CLUSTER_COUNT this reads the whole FAT on every call.
    const std::int32_t free_clusters = filesystem.freeClusterCount();
    const std::uint32_t elapsed_milliseconds = millis() - started_at_milliseconds;

    if (free_clusters < 0)
    {
        ESP_LOGE(tag, "SD free space unavailable after %u ms", elapsed_milliseconds);
        return etl::nullopt;
    }

    ESP_LOGI(tag, "SD free space in %u ms", elapsed_milliseconds);

    return static_cast<std::uint64_t>(free_clusters) * filesystem.bytesPerCluster();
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
