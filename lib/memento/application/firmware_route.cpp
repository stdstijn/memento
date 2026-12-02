#include "firmware_route.hpp"

#include "portal_loop.hpp"

#include <Arduino.h>
#include <Update.h>
#include <esp_app_format.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Firmware";

constexpr int http_ok = 200;
constexpr int http_bad_request = 400;
constexpr int http_internal_error = 500;
constexpr char text_content_type[] = "text/plain";

constexpr char content_type_header[] = "Content-Type";
// The prefix the library itself checks to choose multipart parsing.
constexpr char multipart_content_type_prefix[] = "multipart/";

// The watchdog is fed per chunk and the portal's time limits are only checked between requests,
// so this bounds one upload. A guess until a board log shows how long an image takes.
constexpr std::uint32_t milliseconds_per_second = 1000;
constexpr std::uint32_t update_time_limit_seconds = 10 * 60;
constexpr std::uint32_t update_time_limit_milliseconds =
    update_time_limit_seconds * milliseconds_per_second;

// Steady blue while an image arrives, because breathing during the flash writes started fades on
// fades still running. A red blink when it was not installed.
constexpr LedColor update_failed_color{64, 0, 0};
constexpr std::uint32_t update_failed_blink_milliseconds = 250;
constexpr std::uint32_t update_failed_signal_milliseconds = 3000;

// After "updated" the session ends and Wi-Fi goes off at once, which can drop the reply before it
// leaves; this pause gives it time. A guess, not measured.
constexpr std::uint32_t updated_reply_settle_milliseconds = 500;

} // namespace

FirmwareRoute::FirmwareRoute(
    CaptivePortal& captive_portal,
    PowerManager& power_manager,
    StatusLed& status_led)
    : captive_portal(captive_portal),
      power_manager(power_manager),
      status_led(status_led),
      update_outcome(UpdateOutcome::None),
      update_started_at_milliseconds(0),
      received_bytes(0)
{
}

void FirmwareRoute::register_route()
{
    captive_portal.on(
        "/api/firmware",
        HTTP_POST,
        [this]() { answer_update(); },
        [this]() { receive_update(); });
}

bool FirmwareRoute::updated() const
{
    return update_outcome == UpdateOutcome::Written;
}

void FirmwareRoute::receive_update()
{
    WebServer& server = captive_portal.web_server();

    if (!power_manager.feed_watchdog())
    {
        ESP_LOGE(tag, "update stopped: watchdog not fed");
        if (update_outcome == UpdateOutcome::Receiving)
        {
            Update.abort();
            update_outcome = UpdateOutcome::Failed;
        }
        return;
    }

    // A body that is not multipart arrives here in raw mode, where upload() refers to no object
    // or to a previous request's; it is ignored and the handler answers that no file was sent.
    if (!server.header(content_type_header).startsWith(multipart_content_type_prefix))
    {
        return;
    }

    HTTPUpload& upload = server.upload();

    switch (upload.status)
    {
        case UPLOAD_FILE_START:
        {
            start_update();
            break;
        }
        case UPLOAD_FILE_WRITE:
        {
            append_update(upload);
            break;
        }
        case UPLOAD_FILE_END:
        {
            finish_update();
            break;
        }
        case UPLOAD_FILE_ABORTED:
        {
            abort_update();
            break;
        }
    }
}

void FirmwareRoute::start_update()
{
    update_started_at_milliseconds = millis();
    received_bytes = 0;

    if (!Update.begin(UPDATE_SIZE_UNKNOWN))
    {
        update_outcome = failed_outcome("start");
        return;
    }

    ESP_LOGI(tag, "receiving firmware");
    status_led.show(portal_color);
    update_outcome = UpdateOutcome::Receiving;
}

void FirmwareRoute::append_update(HTTPUpload& upload)
{
    if (update_outcome != UpdateOutcome::Receiving)
    {
        return;
    }

    if (millis() - update_started_at_milliseconds >= update_time_limit_milliseconds)
    {
        ESP_LOGE(
            tag,
            "update stopped: not finished within %u s",
            static_cast<unsigned>(update_time_limit_seconds));
        Update.abort();
        update_outcome = UpdateOutcome::TimedOut;
        // The library then reads no more bytes and reports the upload as aborted.
        captive_portal.web_server().client().stop();
        return;
    }

    // With any other first byte the library tries to decrypt the file and reports a flash error;
    // the frame uses no encrypted images, so such a file is no firmware for it.
    if (received_bytes == 0 && (upload.currentSize == 0 || upload.buf[0] != ESP_IMAGE_HEADER_MAGIC))
    {
        ESP_LOGW(tag, "update rejected: not a firmware image");
        Update.abort();
        update_outcome = UpdateOutcome::NotFirmware;
        return;
    }

    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize)
    {
        update_outcome = failed_outcome("write");
        return;
    }

    received_bytes += upload.currentSize;
}

void FirmwareRoute::finish_update()
{
    if (update_outcome != UpdateOutcome::Receiving)
    {
        return;
    }

    // Checks the image and sets it to boot; the running slot stays active when it fails.
    if (!Update.end(true))
    {
        update_outcome = failed_outcome("check");
        return;
    }

    ESP_LOGI(
        tag,
        "firmware written: %u bytes in %u ms; it runs after the restart",
        static_cast<unsigned>(received_bytes),
        static_cast<unsigned>(millis() - update_started_at_milliseconds));

    update_outcome = UpdateOutcome::Written;
}

void FirmwareRoute::abort_update()
{
    switch (update_outcome)
    {
        case UpdateOutcome::Written:
        {
            // The library also reports an abort when the client leaves right after the last chunk.
            ESP_LOGW(tag, "client left before the reply; the new firmware is kept");
            return;
        }
        case UpdateOutcome::None:
        {
            return;
        }
        case UpdateOutcome::Receiving:
        {
            Update.abort();
            ESP_LOGW(tag, "update aborted: client disconnected");
            break;
        }
        case UpdateOutcome::NotFirmware:
        case UpdateOutcome::TimedOut:
        case UpdateOutcome::Failed:
        {
            break;
        }
    }

    update_outcome = UpdateOutcome::None;

    signal_failure();
}

FirmwareRoute::UpdateOutcome FirmwareRoute::failed_outcome(const char* step)
{
    const std::uint8_t error = Update.getError();
    ESP_LOGE(tag, "update %s failed: %s", step, Update.errorString());

    // Clears the library's state, so a later attempt can begin; a no-op when it already did.
    Update.abort();

    switch (error)
    {
        case UPDATE_ERROR_MAGIC_BYTE:
        case UPDATE_ERROR_SIZE:
        case UPDATE_ERROR_SPACE:
        case UPDATE_ERROR_ACTIVATE:
        {
            return UpdateOutcome::NotFirmware;
        }
        default:
        {
            return UpdateOutcome::Failed;
        }
    }
}

void FirmwareRoute::answer_update()
{
    int status = http_internal_error;
    const char* message = "firmware could not be written";

    switch (update_outcome)
    {
        case UpdateOutcome::Written:
        {
            captive_portal.web_server().send(http_ok, text_content_type, "updated");
            delay(updated_reply_settle_milliseconds);
            return;
        }
        case UpdateOutcome::None:
        {
            status = http_bad_request;
            message = "no file in the request";
            break;
        }
        case UpdateOutcome::NotFirmware:
        {
            status = http_bad_request;
            message = "not a firmware image for this frame";
            break;
        }
        case UpdateOutcome::TimedOut:
        {
            message = "the upload took too long";
            break;
        }
        case UpdateOutcome::Receiving:
        {
            // The body ended without the file's end; the half-written image is dropped.
            Update.abort();
            break;
        }
        case UpdateOutcome::Failed:
        {
            break;
        }
    }

    const bool upload_failed = update_outcome != UpdateOutcome::None;
    update_outcome = UpdateOutcome::None;

    captive_portal.web_server().send(status, text_content_type, message);

    if (upload_failed)
    {
        signal_failure();
    }
}

void FirmwareRoute::signal_failure()
{
    status_led.blink(update_failed_color, update_failed_blink_milliseconds);
    delay(update_failed_signal_milliseconds);
    status_led.breathe(portal_color, portal_breath_milliseconds);
}

} // namespace memento
