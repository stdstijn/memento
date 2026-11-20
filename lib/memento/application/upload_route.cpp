#include "upload_route.hpp"

#include "collection_state.hpp"
#include "image_entry.hpp"
#include "image_store.hpp"

#include <Arduino.h>
#include <etl/string_view.h>

namespace memento
{

namespace
{

constexpr char tag[] = "App";

constexpr int http_ok = 200;
constexpr int http_bad_request = 400;
constexpr int http_conflict = 409;
constexpr int http_internal_error = 500;
constexpr int http_insufficient_storage = 507;
constexpr char text_content_type[] = "text/plain";

constexpr char content_type_header[] = "Content-Type";
// The prefix the library itself checks to choose multipart parsing.
constexpr char multipart_content_type_prefix[] = "multipart/";

} // namespace

UploadRoute::UploadRoute(
    CaptivePortal& captive_portal,
    ImageCollection& image_collection,
    StateStore& state_store,
    SDCardManager& sd_card_manager,
    PowerManager& power_manager)
    : captive_portal(captive_portal),
      image_collection(image_collection),
      state_store(state_store),
      power_manager(power_manager),
      image_upload(sd_card_manager),
      upload_outcome(UploadOutcome::None),
      upload_id(),
      upload_started_at_milliseconds(0)
{
}

void UploadRoute::register_route()
{
    // The library calls the upload callback for raw bodies too; Content-Type tells them apart.
    const char* collected_headers[] = {content_type_header};
    captive_portal.web_server().collectHeaders(collected_headers, 1);

    captive_portal.on(
        "/api/images",
        HTTP_POST,
        [this]() { answer_upload(); },
        [this]() { receive_upload(); });
}

void UploadRoute::receive_upload()
{
    WebServer& server = captive_portal.web_server();

    if (!power_manager.feed_watchdog())
    {
        ESP_LOGE(tag, "upload stopped: watchdog not fed");
        image_upload.abort();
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
            start_upload(upload.filename);
            break;
        }
        case UPLOAD_FILE_WRITE:
        {
            append_upload(upload);
            break;
        }
        case UPLOAD_FILE_END:
        {
            finish_upload();
            break;
        }
        case UPLOAD_FILE_ABORTED:
        {
            abort_upload();
            break;
        }
    }
}

void UploadRoute::start_upload(const String& file_name)
{
    upload_started_at_milliseconds = millis();
    upload_id.clear();

    const etl::optional<ImageId> id =
        image_id_from_display_file_name(etl::string_view(file_name.c_str(), file_name.length()));
    if (!id)
    {
        ESP_LOGW(tag, "upload rejected: file name is not <id>.bmp");
        upload_outcome = UploadOutcome::InvalidName;
        return;
    }

    upload_id = *id;

    if (image_collection.contains(upload_id))
    {
        ESP_LOGW(tag, "upload rejected: %s already exists", upload_id.c_str());
        upload_outcome = UploadOutcome::DuplicateId;
        return;
    }
    if (image_collection.full())
    {
        ESP_LOGW(tag, "upload rejected: collection full");
        upload_outcome = UploadOutcome::CollectionFull;
        return;
    }
    if (!image_upload.begin(upload_id))
    {
        upload_outcome = UploadOutcome::StorageError;
        return;
    }

    ESP_LOGI(tag, "receiving %s", upload_id.c_str());
    upload_outcome = UploadOutcome::Receiving;
}

void UploadRoute::append_upload(const HTTPUpload& upload)
{
    if (upload_outcome != UploadOutcome::Receiving)
    {
        return;
    }

    if (!image_upload.append({upload.buf, upload.currentSize}))
    {
        upload_outcome = UploadOutcome::StorageError;
    }
}

void UploadRoute::finish_upload()
{
    if (upload_outcome != UploadOutcome::Receiving)
    {
        return;
    }

    const ImageUpload::Result result = image_upload.finish();
    if (result == ImageUpload::Result::InvalidFile)
    {
        upload_outcome = UploadOutcome::InvalidFile;
        return;
    }
    if (result != ImageUpload::Result::Published)
    {
        upload_outcome = UploadOutcome::StorageError;
        return;
    }

    upload_outcome = register_upload();
}

void UploadRoute::abort_upload()
{
    // The library also reports an abort when the client leaves right after the last chunk.
    if (upload_outcome == UploadOutcome::Published)
    {
        ESP_LOGW(tag, "client left before the reply; %s kept", upload_id.c_str());
    }
    else
    {
        image_upload.abort();
        ESP_LOGW(tag, "upload aborted: client disconnected");
    }

    upload_outcome = UploadOutcome::None;
}

UploadRoute::UploadOutcome UploadRoute::register_upload()
{
    FrameState state = state_store.load();
    // Photos copied over USB since the last save would otherwise shift the shown bits wrongly.
    if (reconcile_collection(state, image_collection))
    {
        ESP_LOGI(tag, "collection changed since the last save; shuffle progress reset");
    }

    ImageStore image_store(image_collection);
    if (!image_store.add_image(upload_id, state))
    {
        ESP_LOGE(tag, "photo %s stored but not added to the collection", upload_id.c_str());
        return UploadOutcome::StateNotSaved;
    }
    if (!state_store.save(state))
    {
        ESP_LOGE(tag, "photo %s stored but state not saved", upload_id.c_str());
        return UploadOutcome::StateNotSaved;
    }

    ESP_LOGI(
        tag,
        "uploaded %s in %u ms; %u photos, shown=%u",
        upload_id.c_str(),
        static_cast<unsigned>(millis() - upload_started_at_milliseconds),
        static_cast<unsigned>(image_collection.count()),
        static_cast<unsigned>(state.shown_images.count()));

    return UploadOutcome::Published;
}

void UploadRoute::answer_upload()
{
    int status = http_internal_error;
    const char* message = "photo could not be stored";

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
        case UploadOutcome::InvalidName:
        {
            status = http_bad_request;
            message = "file name must be <id>.bmp with a-z and 0-9 only";
            break;
        }
        case UploadOutcome::InvalidFile:
        {
            status = http_bad_request;
            message = "not a 600x448 display BMP in the panel colors";
            break;
        }
        case UploadOutcome::DuplicateId:
        {
            status = http_conflict;
            message = "a photo with this name already exists";
            break;
        }
        case UploadOutcome::CollectionFull:
        {
            status = http_insufficient_storage;
            message = "photo collection is full";
            break;
        }
        case UploadOutcome::StateNotSaved:
        {
            message = "photo stored; progress not saved";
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
