#include "memento_application.hpp"

#include "collection_state.hpp"

#include <Arduino.h>
#include <etl/string.h>

#include <cstdio>

namespace memento
{

namespace
{

constexpr char tag[] = "App";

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

} // namespace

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

} // namespace memento
