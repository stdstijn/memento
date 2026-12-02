#include "portal_routes.hpp"

#include "battery_curve.hpp"
#include "build_info.hpp"
#include "caption_text.hpp"
#include "collection_state.hpp"
#include "epoch_text.hpp"
#include "image_entry.hpp"
#include "install_record.hpp"
#include "interval_text.hpp"
#include "json_text.hpp"
#include "quiet_text.hpp"
#include "wifi_credentials.hpp"

#include <Arduino.h>
#include <etl/array.h>
#include <etl/span.h>
#include <etl/string.h>
#include <etl/string_view.h>
#include <uri/UriBraces.h>

#include <cstdio>

namespace memento
{

namespace
{

constexpr char tag[] = "App";

constexpr int http_ok = 200;
constexpr int http_not_modified = 304;
constexpr int http_bad_request = 400;
constexpr int http_not_found = 404;
constexpr int http_internal_error = 500;
constexpr char json_content_type[] = "application/json";
constexpr char text_content_type[] = "text/plain";
constexpr char caption_content_type[] = "text/plain; charset=utf-8";
constexpr char bmp_content_type[] = "image/bmp";
constexpr char jpeg_content_type[] = "image/jpeg";
constexpr char png_content_type[] = "image/png";
constexpr char content_type_header[] = "Content-Type";

// The list and status change with every delete; a cached copy would show a deleted photo.
constexpr char cache_control_header[] = "Cache-Control";
constexpr char no_store[] = "no-store";

// Thumbnails and previews are kept by the browser for 30 days, so a returning visit loads none it
// has seen. The card has no reliable file dates, so the file size is the validator: after that
// the browser asks with If-None-Match and an unchanged file is answered 304 without data. A file
// replaced under the same name (a tool re-run) can show stale until then.
constexpr char picture_cache_control[] = "private, max-age=2592000";
constexpr char etag_header[] = "ETag";
constexpr char if_none_match_header[] = "If-None-Match";
// The 20 digits of the largest 64-bit number, two quotes and the terminator.
constexpr std::size_t etag_capacity = 23;

// One TCP segment (CONFIG_LWIP_TCP_MSS), so each write fills a segment.
constexpr std::size_t image_send_chunk_size = 1436;

// {"start":23,"end":23,"rule":""} around the longest rule, and the terminator.
constexpr std::size_t quiet_text_capacity = 32 + max_time_zone_rule_length;
// The build's version (git describe, about 25 characters) or build time ("2026-12-02 22:55 UTC") in
// quotes; null when it does not fit.
constexpr std::size_t version_text_capacity = 48;
// `,"updated":` and the 10 digits of the largest 32-bit number.
constexpr std::size_t install_field_capacity = 32;
// The status JSON: numbers of at most 20 digits, two photo ids, the problem line, the RTC time, the
// quiet hours, the network name, the version, the build time and the install time. Room for the
// largest of each; a new field may need a bump, and a status that does not fit gets a 500.
constexpr std::size_t status_capacity =
    512 + quiet_text_capacity + 2 * version_text_capacity + install_field_capacity;
constexpr std::size_t network_text_capacity =
    wifi_ssid_max_length * json_longest_escape_length + json_quotes_length;
// The 20 digits of the largest 64-bit number and the terminator.
constexpr std::size_t free_bytes_text_capacity = 21;
// A panel message line of at most 32 characters, two quotes and the terminator.
constexpr std::size_t last_problem_text_capacity = 35;
// The longest photo id, two quotes and the terminator; also used for the next photo.
constexpr std::size_t current_text_capacity = max_image_id_length + 3;
// The 10 digits of the largest 32-bit number and the terminator.
constexpr std::size_t rtc_epoch_text_capacity = 11;
// "null" or 0 to 100.
constexpr std::size_t battery_percent_text_capacity = 5;

// The library puts a plain-text body into this argument.
constexpr char plain_body_argument[] = "plain";
// {"was_set":false,"offset_seconds":,"was_lost":false} with a 64-bit number and the terminator.
constexpr std::size_t clock_answer_capacity = 80;

// Near one TCP segment, so a full list goes out in a few writes instead of one per id.
constexpr std::size_t image_list_chunk_capacity = 1400;
// A comma, two quotes and the closing bracket around the longest id.
constexpr std::size_t image_list_entry_capacity = max_image_id_length + 4;

} // namespace

PortalRoutes::PortalRoutes(
    CaptivePortal& captive_portal,
    ImageCollection& image_collection,
    ImageDirectory& image_directory,
    StateStore& state_store,
    SDCardManager& sd_card_manager,
    BatteryMonitor& battery_monitor,
    PowerManager& power_manager,
    RTCManager& rtc_manager,
    StatusLed& status_led,
    const FrameProblem& earlier_problem)
    : captive_portal(captive_portal),
      image_collection(image_collection),
      image_directory(image_directory),
      state_store(state_store),
      sd_card_manager(sd_card_manager),
      battery_monitor(battery_monitor),
      power_manager(power_manager),
      rtc_manager(rtc_manager),
      earlier_problem(earlier_problem),
      upload_route(captive_portal, image_collection, state_store, sd_card_manager, power_manager),
      firmware_route(captive_portal, power_manager, status_led),
      thumbnail_store(sd_card_manager),
      caption_store(sd_card_manager),
      thumbnail_route(
          captive_portal,
          image_collection,
          thumbnail_store,
          power_manager,
          ThumbnailStore::Kind::Thumbnail),
      preview_route(
          captive_portal,
          image_collection,
          thumbnail_store,
          power_manager,
          ThumbnailStore::Kind::Preview),
      requested_finish(FinishRequest::None)
{
}

void PortalRoutes::register_routes()
{
    captive_portal.on("/api/images", HTTP_GET, [this]() { serve_image_list(); });
    captive_portal.on("/api/status", HTTP_GET, [this]() { serve_status(); });
    captive_portal.on(UriBraces("/images/{}.bmp"), HTTP_GET, [this]() { serve_image_file(); });
    captive_portal.on(UriBraces("/api/images/{}"), HTTP_DELETE, [this]() { delete_image(); });
    captive_portal.on(
        UriBraces("/thumbs/{}.jpg"),
        HTTP_GET,
        [this]() { serve_thumbnail_file(ThumbnailStore::Kind::Thumbnail); });
    captive_portal.on(
        UriBraces("/previews/{}.png"),
        HTTP_GET,
        [this]() { serve_thumbnail_file(ThumbnailStore::Kind::Preview); });
    captive_portal.on(UriBraces("/captions/{}.txt"), HTTP_GET, [this]() { serve_caption(); });
    captive_portal.on(UriBraces("/api/captions/{}"), HTTP_POST, [this]() { save_caption(); });
    captive_portal.on("/api/finish", HTTP_POST, [this]() { finish_session(); });
    captive_portal.on("/api/time", HTTP_POST, [this]() { set_clock(); });
    captive_portal.on("/api/interval", HTTP_POST, [this]() { set_interval(); });
    captive_portal.on("/api/quiet", HTTP_POST, [this]() { set_quiet_hours(); });
    captive_portal.on("/api/next", HTTP_POST, [this]() { pick_next_image(); });
    captive_portal.on("/api/next", HTTP_DELETE, [this]() { clear_next_image(); });
    captive_portal.on("/api/show", HTTP_POST, [this]() { show_image(); });

    // The library calls the upload callbacks for raw bodies too; the upload routes tell them apart
    // by Content-Type. If-None-Match lets a cached picture be answered 304. collectHeaders()
    // replaces the list, so it is called once, here.
    etl::array<const char*, 2> collected_headers{content_type_header, if_none_match_header};
    captive_portal.web_server().collectHeaders(collected_headers.data(), collected_headers.size());

    upload_route.register_route();
    firmware_route.register_route();
    thumbnail_route.register_route();
    preview_route.register_route();
}

FinishRequest PortalRoutes::finish_request() const
{
    if (firmware_route.updated())
    {
        return FinishRequest::FirmwareUpdated;
    }

    return requested_finish;
}

void PortalRoutes::finish_session()
{
    WebServer& server = captive_portal.web_server();

    server.sendHeader(cache_control_header, no_store);
    server.send(http_ok, text_content_type, "finishing");
    requested_finish = FinishRequest::Requested;

    ESP_LOGI(tag, "finish requested");
}

void PortalRoutes::set_clock()
{
    WebServer& server = captive_portal.web_server();
    const String body = server.arg(plain_body_argument);
    const etl::optional<std::uint32_t> phone_epoch =
        parse_epoch_seconds(etl::string_view(body.c_str(), body.length()));

    if (!phone_epoch.has_value())
    {
        ESP_LOGW(tag, "clock not set: the request held no time in seconds");
        server.send(http_bad_request, text_content_type, "not a time in seconds");
        return;
    }

    const bool was_set = rtc_manager.is_set();
    std::int64_t offset_seconds = 0;
    if (was_set)
    {
        offset_seconds = static_cast<std::int64_t>(rtc_manager.get_epoch()) -
                         static_cast<std::int64_t>(*phone_epoch);
    }

    // A time-zone rule is saved only through the portal, which sets the clock on every open, so an
    // unset clock with a rule lost its time: its power or oscillator failed (a flat coin cell).
    bool was_lost = false;
    if (!was_set)
    {
        was_lost = !state_store.load().time_zone_rule.empty();
    }

    rtc_manager.set_epoch(*phone_epoch);

    if (was_lost)
    {
        ESP_LOGW(tag, "RTC had lost its time; set to %u", static_cast<unsigned>(*phone_epoch));
    }
    else if (!was_set)
    {
        ESP_LOGI(tag, "RTC was not set; set to %u", static_cast<unsigned>(*phone_epoch));
    }
    else if (offset_seconds < 0)
    {
        ESP_LOGI(
            tag,
            "RTC was %lld s behind; set to %u",
            static_cast<long long>(-offset_seconds),
            static_cast<unsigned>(*phone_epoch));
    }
    else
    {
        ESP_LOGI(
            tag,
            "RTC was %lld s ahead; set to %u",
            static_cast<long long>(offset_seconds),
            static_cast<unsigned>(*phone_epoch));
    }

    etl::array<char, clock_answer_capacity> answer{};
    const char* was_set_text = "false";
    if (was_set)
    {
        was_set_text = "true";
    }
    const char* was_lost_text = "false";
    if (was_lost)
    {
        was_lost_text = "true";
    }
    std::snprintf(
        answer.data(),
        answer.size(),
        "{\"was_set\":%s,\"offset_seconds\":%lld,\"was_lost\":%s}",
        was_set_text,
        static_cast<long long>(offset_seconds),
        was_lost_text);

    server.sendHeader(cache_control_header, no_store);
    server.send(http_ok, json_content_type, answer.data());
}

void PortalRoutes::set_interval()
{
    WebServer& server = captive_portal.web_server();
    const String body = server.arg(plain_body_argument);
    const etl::optional<std::uint32_t> interval_seconds =
        parse_interval_seconds(etl::string_view(body.c_str(), body.length()));

    if (!interval_seconds.has_value())
    {
        ESP_LOGW(tag, "interval not set: the request held no offered interval");
        server.send(http_bad_request, text_content_type, "not an offered interval");
        return;
    }

    FrameState state = state_store.load();
    state.interval_seconds = *interval_seconds;

    if (!state_store.save(state))
    {
        ESP_LOGE(tag, "interval not saved");
        server.send(http_internal_error, text_content_type, "interval not saved");
        return;
    }

    server.sendHeader(cache_control_header, no_store);
    server.send(http_ok, text_content_type, "saved");

    ESP_LOGI(tag, "interval set to %u s", static_cast<unsigned>(*interval_seconds));
}

void PortalRoutes::set_quiet_hours()
{
    WebServer& server = captive_portal.web_server();
    const String body = server.arg(plain_body_argument);
    const etl::optional<QuietSetting> setting =
        parse_quiet_setting(etl::string_view(body.c_str(), body.length()));

    if (!setting.has_value())
    {
        ESP_LOGW(tag, "quiet hours not set: the request held no valid setting");
        server.send(http_bad_request, text_content_type, "not a quiet-hours setting");
        return;
    }

    FrameState state = state_store.load();
    state.quiet_start_hour = setting->start_hour;
    state.quiet_end_hour = setting->end_hour;
    state.time_zone_rule = setting->time_zone_rule;

    if (!state_store.save(state))
    {
        ESP_LOGE(tag, "quiet hours not saved");
        server.send(http_internal_error, text_content_type, "quiet hours not saved");
        return;
    }

    server.sendHeader(cache_control_header, no_store);
    server.send(http_ok, text_content_type, "saved");

    ESP_LOGI(
        tag,
        "quiet hours set to %u to %u, rule \"%s\"",
        static_cast<unsigned>(setting->start_hour),
        static_cast<unsigned>(setting->end_hour),
        setting->time_zone_rule.c_str());
}

void PortalRoutes::pick_next_image()
{
    WebServer& server = captive_portal.web_server();
    const String body = server.arg(plain_body_argument);

    if (!save_next_image(etl::string_view(body.c_str(), body.length())))
    {
        return;
    }

    server.sendHeader(cache_control_header, no_store);
    server.send(http_ok, text_content_type, "saved");

    ESP_LOGI(tag, "next photo picked: %s", body.c_str());
}

// Show now: the photo becomes the Show next pick, and the session ends so that the cycle after it
// takes the pick at once. It replaces a pick of another photo.
void PortalRoutes::show_image()
{
    WebServer& server = captive_portal.web_server();
    const String body = server.arg(plain_body_argument);

    if (!save_next_image(etl::string_view(body.c_str(), body.length())))
    {
        return;
    }

    server.sendHeader(cache_control_header, no_store);
    server.send(http_ok, text_content_type, "showing");
    requested_finish = FinishRequest::ShowPhoto;

    ESP_LOGI(tag, "show photo requested: %s", body.c_str());
}

// Answers 400 for an id that cannot name a photo and 404 for one that is not in the collection, and
// logs it as `action`. True when it answered, so the caller returns.
bool PortalRoutes::reject_unknown_photo(etl::string_view id, const char* action)
{
    WebServer& server = captive_portal.web_server();

    if (!is_valid_image_id(id))
    {
        ESP_LOGW(tag, "%s: invalid id", action);
        server.send(http_bad_request, text_content_type, "invalid photo id");
        return true;
    }
    if (!image_collection.contains(id))
    {
        ESP_LOGW(tag, "%s: %.*s not found", action, static_cast<int>(id.size()), id.data());
        server.send(http_not_found, text_content_type, "photo not found");
        return true;
    }

    return false;
}

// Saves an existing photo as the Show next pick; on failure it answers the request itself.
bool PortalRoutes::save_next_image(etl::string_view id)
{
    WebServer& server = captive_portal.web_server();

    if (reject_unknown_photo(id, "next photo not picked"))
    {
        return false;
    }

    FrameState state = state_store.load();
    state.next_image_id.assign(id.begin(), id.end());

    if (!state_store.save(state))
    {
        ESP_LOGE(tag, "next photo not saved");
        server.send(http_internal_error, text_content_type, "next photo not saved");
        return false;
    }

    return true;
}

void PortalRoutes::clear_next_image()
{
    WebServer& server = captive_portal.web_server();

    FrameState state = state_store.load();
    state.next_image_id.clear();

    if (!state_store.save(state))
    {
        ESP_LOGE(tag, "next photo not cleared");
        server.send(http_internal_error, text_content_type, "next photo not cleared");
        return;
    }

    server.sendHeader(cache_control_header, no_store);
    server.send(http_ok, text_content_type, "cleared");

    ESP_LOGI(tag, "next photo cleared");
}

void PortalRoutes::serve_caption()
{
    WebServer& server = captive_portal.web_server();
    const String id_argument = server.pathArg(0);
    const etl::string_view id(id_argument.c_str(), id_argument.length());

    if (reject_unknown_photo(id, "caption request rejected"))
    {
        return;
    }

    const etl::optional<CaptionText> caption = caption_store.read(id);
    if (!caption)
    {
        server.send(http_not_found, text_content_type, "no caption");
        return;
    }

    // A caption can change, so a cached copy would show an old one.
    server.sendHeader(cache_control_header, no_store);
    server.send(http_ok, caption_content_type, caption->c_str());

    ESP_LOGI(tag, "served caption of %s", id_argument.c_str());
}

void PortalRoutes::save_caption()
{
    WebServer& server = captive_portal.web_server();
    const String id_argument = server.pathArg(0);
    const etl::string_view id(id_argument.c_str(), id_argument.length());

    if (reject_unknown_photo(id, "caption not saved"))
    {
        return;
    }

    const String body = server.arg(plain_body_argument);

    // The library's String stops at a zero byte, so a shorter body than was sent held one.
    if (static_cast<int>(body.length()) != server.clientContentLength())
    {
        ESP_LOGW(tag, "caption of %s not saved: the body held a zero byte", id_argument.c_str());
        server.send(http_bad_request, text_content_type, "not a valid caption");
        return;
    }

    if (body.isEmpty())
    {
        if (!caption_store.remove(id))
        {
            server.send(http_internal_error, text_content_type, "caption not removed");
            return;
        }
        server.sendHeader(cache_control_header, no_store);
        server.send(http_ok, text_content_type, "removed");
        return;
    }

    const etl::string_view caption(body.c_str(), body.length());
    if (!is_valid_caption(caption))
    {
        ESP_LOGW(tag, "caption of %s not saved: not a valid caption", id_argument.c_str());
        server.send(http_bad_request, text_content_type, "not a valid caption");
        return;
    }

    if (!caption_store.write(id, caption))
    {
        server.send(http_internal_error, text_content_type, "caption not saved");
        return;
    }

    server.sendHeader(cache_control_header, no_store);
    server.send(http_ok, text_content_type, "saved");
}

void PortalRoutes::serve_image_list()
{
    WebServer& server = captive_portal.web_server();

    server.sendHeader(cache_control_header, no_store);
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

void PortalRoutes::serve_status()
{
    WebServer& server = captive_portal.web_server();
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

    // The first line of the panel message, in quotes, or null when there is no problem.
    char last_problem_text[last_problem_text_capacity] = "null";
    const etl::span<const char* const> problem_message = problem_lines(earlier_problem);
    if (!problem_message.empty())
    {
        std::snprintf(
            last_problem_text,
            sizeof(last_problem_text),
            "\"%s\"",
            problem_message.front());
    }

    // The id of the photo on the panel, in quotes, or null when the frame shows none.
    char current_text[current_text_capacity] = "null";
    if (!state.current_image_id.empty())
    {
        std::snprintf(current_text, sizeof(current_text), "\"%s\"", state.current_image_id.c_str());
    }

    // The id of the photo picked to come next, in quotes, or null when none was picked.
    char next_text[current_text_capacity] = "null";
    if (!state.next_image_id.empty())
    {
        std::snprintf(next_text, sizeof(next_text), "\"%s\"", state.next_image_id.c_str());
    }

    // The access point's name; it may hold any bytes, so it is escaped. null if it does not fit.
    etl::string<network_text_capacity> network_text;
    if (!append_json_string(network_text, captive_portal.network_name()))
    {
        network_text.assign("null");
    }

    // The RTC's time in UTC seconds, or null when it was never set or lost power.
    char rtc_epoch_text[rtc_epoch_text_capacity] = "null";
    if (rtc_manager.is_set())
    {
        std::snprintf(
            rtc_epoch_text,
            sizeof(rtc_epoch_text),
            "%u",
            static_cast<unsigned>(rtc_manager.get_epoch()));
    }

    // The quiet hours with their rule, or null when there are none. The stored rule holds only
    // characters that need no escaping, and the decoder guarantees its terminator.
    char quiet_text[quiet_text_capacity] = "null";
    if (state.quiet_start_hour != state.quiet_end_hour)
    {
        std::snprintf(
            quiet_text,
            sizeof(quiet_text),
            "{\"start\":%u,\"end\":%u,\"rule\":\"%s\"}",
            static_cast<unsigned>(state.quiet_start_hour),
            static_cast<unsigned>(state.quiet_end_hour),
            state.time_zone_rule.c_str());
    }

    // Read once so the two values agree. Wi-Fi is on, so this reads a little lower than the cycle's
    // reading, which decides the hold.
    const std::uint32_t battery_millivolt = battery_monitor.read_voltage_mv();
    const etl::optional<std::uint8_t> percent = battery_percent(battery_millivolt);

    // The page shows the percentage; Details keeps the voltage for calibration.
    char battery_percent_text[battery_percent_text_capacity] = "null";
    if (percent.has_value())
    {
        std::snprintf(
            battery_percent_text,
            sizeof(battery_percent_text),
            "%u",
            static_cast<unsigned>(percent.value()));
    }

    // The saved hold, so the page shows Low exactly when the frame has stopped refreshing.
    const char* battery_hold_text = "false";
    if (state.low_battery_hold)
    {
        battery_hold_text = "true";
    }

    etl::string<version_text_capacity> version_text;
    if (!append_json_string(version_text, build_info().version))
    {
        version_text.assign("null");
    }

    etl::string<version_text_capacity> built_text;
    if (!append_json_string(built_text, build_info().build_time))
    {
        built_text.assign("null");
    }

    // When the running firmware was installed through the portal, or null when it was not (or the
    // time was not saved).
    char updated_text[rtc_epoch_text_capacity] = "null";
    InstallRecord install_record;
    const etl::optional<std::uint32_t> installed_epoch =
        install_record.installed_epoch_of(build_info().version);
    if (installed_epoch.has_value())
    {
        std::snprintf(
            updated_text,
            sizeof(updated_text),
            "%u",
            static_cast<unsigned>(installed_epoch.value()));
    }

    // Whether the last firmware installed here crashed and the previous one came back.
    const char* update_failed_text = "false";
    if (power_manager.firmware_rolled_back())
    {
        update_failed_text = "true";
    }

    char status[status_capacity];
    const int length = std::snprintf(
        status,
        sizeof(status),
        "{\"count\":%u,\"max\":%u,\"shown\":%u,\"current\":%s,\"next\":%s,"
        "\"interval_seconds\":%u,\"quiet\":%s,"
        "\"rtc_epoch\":%s,\"battery_mv\":%u,\"battery_percent\":%s,\"battery_hold\":%s,"
        "\"sd_free_bytes\":%s,"
        "\"network\":%s,"
        "\"version\":%s,\"built\":%s,\"updated\":%s,\"update_failed\":%s,"
        "\"last_problem\":%s}",
        static_cast<unsigned>(image_collection.count()),
        static_cast<unsigned>(max_images),
        static_cast<unsigned>(state.shown_images.count()),
        current_text,
        next_text,
        static_cast<unsigned>(state.interval_seconds),
        quiet_text,
        rtc_epoch_text,
        static_cast<unsigned>(battery_millivolt),
        battery_percent_text,
        battery_hold_text,
        free_bytes_text,
        network_text.c_str(),
        version_text.c_str(),
        built_text.c_str(),
        updated_text,
        update_failed_text,
        last_problem_text);

    if (length < 0 || static_cast<std::size_t>(length) >= sizeof(status))
    {
        ESP_LOGE(tag, "status does not fit %u bytes", static_cast<unsigned>(sizeof(status)));
        server.send(http_internal_error, text_content_type, "status too large");
        return;
    }

    server.sendHeader(cache_control_header, no_store);
    server.send(http_ok, json_content_type, status);

    ESP_LOGI(tag, "served status: %s", status);
}

void PortalRoutes::serve_image_file()
{
    WebServer& server = captive_portal.web_server();
    const String id_argument = server.pathArg(0);
    const etl::string_view id(id_argument.c_str(), id_argument.length());

    if (reject_unknown_photo(id, "photo request rejected"))
    {
        return;
    }

    const ImagePath path = display_image_path(id);
    FsFile file = sd_card_manager.get_filesystem().open(path.c_str(), O_RDONLY);
    if (!file)
    {
        ESP_LOGE(tag, "photo %s could not be opened", id_argument.c_str());
        server.send(http_internal_error, text_content_type, "photo could not be opened");
        return;
    }

    send_file(file, path, bmp_content_type);
}

void PortalRoutes::serve_thumbnail_file(ThumbnailStore::Kind kind)
{
    WebServer& server = captive_portal.web_server();
    const String id_argument = server.pathArg(0);
    const etl::string_view id(id_argument.c_str(), id_argument.length());

    // A thumbnail left behind by a photo deleted on a PC is not served.
    if (reject_unknown_photo(id, "thumbnail request rejected"))
    {
        return;
    }

    // Photos uploaded before thumbnails or previews existed have none; the page falls back.
    const ImagePath path = ThumbnailStore::published_path_of(id, kind);
    FsFile file = sd_card_manager.get_filesystem().open(path.c_str(), O_RDONLY);
    if (!file)
    {
        ESP_LOGD(tag, "no %s", path.c_str());

        const char* message = "thumbnail not found";
        if (kind == ThumbnailStore::Kind::Preview)
        {
            message = "preview not found";
        }
        server.send(http_not_found, text_content_type, message);
        return;
    }

    etl::array<char, etag_capacity> etag{};
    std::snprintf(
        etag.data(),
        etag.size(),
        "\"%llu\"",
        static_cast<unsigned long long>(file.size()));
    server.sendHeader(cache_control_header, picture_cache_control);
    server.sendHeader(etag_header, etag.data());

    if (server.header(if_none_match_header) == etag.data())
    {
        file.close();
        server.send(http_not_modified);
        ESP_LOGI(tag, "%s not modified", path.c_str());
        return;
    }

    const char* content_type = jpeg_content_type;
    if (kind == ThumbnailStore::Kind::Preview)
    {
        content_type = png_content_type;
    }

    send_file(file, path, content_type);
}

void PortalRoutes::send_file(FsFile& file, const ImagePath& path, const char* content_type)
{
    WebServer& server = captive_portal.web_server();
    const std::uint32_t started_at_milliseconds = millis();
    const std::size_t file_size = static_cast<std::size_t>(file.size());

    // The headers carry the file size and no body; send() logs a harmless empty-content warning.
    server.setContentLength(file_size);
    server.send(http_ok, content_type, "");

    WiFiClient client = server.client();
    etl::array<std::uint8_t, image_send_chunk_size> chunk{};
    std::size_t sent_bytes = 0;

    while (sent_bytes < file_size)
    {
        if (!power_manager.feed_watchdog())
        {
            ESP_LOGE(tag, "%s send stopped: watchdog not fed", path.c_str());
            break;
        }

        const int read_bytes = file.read(chunk.data(), chunk.size());
        if (read_bytes <= 0)
        {
            ESP_LOGE(
                tag,
                "%s read failed at %u bytes",
                path.c_str(),
                static_cast<unsigned>(sent_bytes));
            break;
        }

        // A write returns less than asked once the client stopped reading for about 10 s or
        // disconnected; the headers are already sent, so closing the connection is the only signal.
        const std::size_t written_bytes =
            client.write(chunk.data(), static_cast<std::size_t>(read_bytes));
        sent_bytes += written_bytes;

        if (written_bytes != static_cast<std::size_t>(read_bytes))
        {
            ESP_LOGW(
                tag,
                "%s send stopped at %u bytes",
                path.c_str(),
                static_cast<unsigned>(sent_bytes));
            break;
        }
    }

    file.close();

    if (sent_bytes == file_size)
    {
        ESP_LOGI(
            tag,
            "served %s in %u ms",
            path.c_str(),
            static_cast<unsigned>(millis() - started_at_milliseconds));
    }
}

void PortalRoutes::delete_image()
{
    WebServer& server = captive_portal.web_server();
    const String id_argument = server.pathArg(0);
    const etl::string_view id(id_argument.c_str(), id_argument.length());

    if (reject_unknown_photo(id, "delete rejected"))
    {
        return;
    }

    FrameState state = state_store.load();
    // Photos copied over USB since the last save would otherwise shift the shown bits wrongly.
    if (reconcile_collection(state, image_collection))
    {
        ESP_LOGI(tag, "collection changed since the last save; shuffle progress reset");
    }

    if (!image_directory.remove_file(id))
    {
        server.send(http_internal_error, text_content_type, "photo file could not be removed");
        return;
    }
    thumbnail_store.remove(id);
    caption_store.remove(id);

    if (!memento::delete_image(state, image_collection, id))
    {
        ESP_LOGE(tag, "photo %s removed but not in the collection", id_argument.c_str());
        server.send(http_internal_error, text_content_type, "photo list out of date");
        return;
    }

    if (!state_store.save(state))
    {
        ESP_LOGE(tag, "photo %s removed but state not saved", id_argument.c_str());
        server.send(http_internal_error, text_content_type, "photo removed; progress not saved");
        return;
    }

    server.send(http_ok, text_content_type, "deleted");

    ESP_LOGI(
        tag,
        "deleted %s; %u photos left, shown=%u",
        id_argument.c_str(),
        static_cast<unsigned>(image_collection.count()),
        static_cast<unsigned>(state.shown_images.count()));
}

etl::optional<std::uint64_t> PortalRoutes::measure_sd_free_bytes()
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

} // namespace memento
