#include "thumbnail_route.hpp"

#include "image_entry.hpp"

#include <Arduino.h>
#include <etl/string_view.h>
#include <uri/UriBraces.h>

namespace memento
{

namespace
{

constexpr char tag[] = "App";

constexpr int http_ok = 200;
constexpr int http_bad_request = 400;
constexpr int http_not_found = 404;
constexpr int http_internal_error = 500;
constexpr char text_content_type[] = "text/plain";

constexpr char content_type_header[] = "Content-Type";
// The prefix the library itself checks to choose multipart parsing.
constexpr char multipart_content_type_prefix[] = "multipart/";

constexpr char thumbnail_upload_uri[] = "/api/thumbs/{}";
constexpr char preview_upload_uri[] = "/api/previews/{}";

} // namespace

ThumbnailRoute::ThumbnailRoute(
    CaptivePortal& captive_portal,
    ImageCollection& image_collection,
    ThumbnailStore& thumbnail_store,
    PowerManager& power_manager,
    ThumbnailStore::Kind kind)
    : captive_portal(captive_portal),
      image_collection(image_collection),
      thumbnail_store(thumbnail_store),
      power_manager(power_manager),
      kind(kind),
      upload_outcome(UploadOutcome::None)
{
}

void ThumbnailRoute::register_route()
{
    const char* uri = thumbnail_upload_uri;
    if (kind == ThumbnailStore::Kind::Preview)
    {
        uri = preview_upload_uri;
    }

    captive_portal.on(
        UriBraces(uri),
        HTTP_POST,
        [this]() { answer_upload(); },
        [this]() { receive_upload(); });
}

void ThumbnailRoute::receive_upload()
{
    WebServer& server = captive_portal.web_server();

    if (!power_manager.feed_watchdog())
    {
        ESP_LOGE(tag, "thumbnail upload stopped: watchdog not fed");
        thumbnail_store.abort_upload();
        upload_outcome = UploadOutcome::StorageError;
        return;
    }

    // A body that is not multipart arrives here in raw mode, where upload() refers to no object
    // or to a previous request's; it is ignored and the handler answers that no file was sent.
    if (!server.header(content_type_header).startsWith(multipart_content_type_prefix))
    {
        return;
    }

    const HTTPUpload& upload = server.upload();

    switch (upload.status)
    {
        case UPLOAD_FILE_START:
        {
            start_upload();
            break;
        }
        case UPLOAD_FILE_WRITE:
        {
            if (upload_outcome == UploadOutcome::Receiving &&
                !thumbnail_store.append({upload.buf, upload.currentSize}))
            {
                upload_outcome = UploadOutcome::StorageError;
            }
            break;
        }
        case UPLOAD_FILE_END:
        {
            finish_upload();
            break;
        }
        case UPLOAD_FILE_ABORTED:
        {
            // The library also reports an abort when the client leaves right after the last chunk.
            if (upload_outcome == UploadOutcome::Published)
            {
                ESP_LOGW(tag, "client left before the reply; thumbnail kept");
            }
            else
            {
                thumbnail_store.abort_upload();
                ESP_LOGW(tag, "thumbnail upload aborted: client disconnected");
            }

            upload_outcome = UploadOutcome::None;
            break;
        }
    }
}

void ThumbnailRoute::start_upload()
{
    const String id_argument = captive_portal.web_server().pathArg(0);
    const etl::string_view id(id_argument.c_str(), id_argument.length());

    if (!is_valid_image_id(id))
    {
        ESP_LOGW(tag, "thumbnail or preview rejected: invalid id");
        upload_outcome = UploadOutcome::InvalidId;
        return;
    }
    if (!image_collection.contains(id))
    {
        ESP_LOGW(tag, "thumbnail or preview rejected: photo %s not found", id_argument.c_str());
        upload_outcome = UploadOutcome::PhotoNotFound;
        return;
    }
    if (!thumbnail_store.begin_upload(id, kind))
    {
        upload_outcome = UploadOutcome::StorageError;
        return;
    }

    upload_outcome = UploadOutcome::Receiving;
}

void ThumbnailRoute::finish_upload()
{
    if (upload_outcome != UploadOutcome::Receiving)
    {
        return;
    }

    const ThumbnailStore::Result result = thumbnail_store.finish_upload();
    if (result == ThumbnailStore::Result::Published)
    {
        upload_outcome = UploadOutcome::Published;
        return;
    }
    if (result == ThumbnailStore::Result::InvalidFile)
    {
        upload_outcome = UploadOutcome::InvalidFile;
        return;
    }

    upload_outcome = UploadOutcome::StorageError;
}

void ThumbnailRoute::answer_upload()
{
    int status = http_internal_error;
    const char* message = "thumbnail could not be stored";

    switch (upload_outcome)
    {
        case UploadOutcome::Published:
        {
            status = http_ok;
            message = "uploaded";
            break;
        }
        case UploadOutcome::None:
        {
            status = http_bad_request;
            message = "no file in the request";
            break;
        }
        case UploadOutcome::InvalidId:
        {
            status = http_bad_request;
            message = "invalid photo id";
            break;
        }
        case UploadOutcome::PhotoNotFound:
        {
            status = http_not_found;
            message = "photo not found";
            break;
        }
        case UploadOutcome::InvalidFile:
        {
            status = http_bad_request;
            message = "not a JPEG of at most 32 KB";
            if (kind == ThumbnailStore::Kind::Preview)
            {
                message = "not a PNG of at most 128 KB";
            }
            break;
        }
        case UploadOutcome::Receiving:
        case UploadOutcome::StorageError:
        {
            break;
        }
    }

    upload_outcome = UploadOutcome::None;
    captive_portal.web_server().send(status, text_content_type, message);
}

} // namespace memento
