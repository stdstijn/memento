#pragma once

#include "captive_portal.hpp"
#include "image_collection.hpp"
#include "power_manager.hpp"
#include "thumbnail_store.hpp"

#include <cstdint>

namespace memento
{

// POST /api/thumbs/<id> (JPEG thumbnail) or POST /api/previews/<id> (PNG preview), chosen by the
// kind: receives one multipart file for an existing photo. It must be multipart because the
// library turns a raw body into a String, which stops at the first zero byte.
class ThumbnailRoute
{
public:
    ThumbnailRoute(
        CaptivePortal& captive_portal,
        ImageCollection& image_collection,
        ThumbnailStore& thumbnail_store,
        PowerManager& power_manager,
        ThumbnailStore::Kind kind);

    void register_route();

private:
    // What the upload callback found, kept for the route handler that answers after the last chunk.
    enum class UploadOutcome : std::uint8_t
    {
        None,
        Receiving,
        Published,
        InvalidId,
        PhotoNotFound,
        InvalidFile,
        StorageError,
    };

    // Runs for every multipart chunk inside handleClient, so it feeds the watchdog itself.
    void receive_upload();
    void start_upload();
    void finish_upload();

    // Answers with the recorded outcome. Not called when the client disconnected mid-upload.
    void answer_upload();

    CaptivePortal& captive_portal;
    ImageCollection& image_collection;
    ThumbnailStore& thumbnail_store;
    PowerManager& power_manager;
    const ThumbnailStore::Kind kind;

    UploadOutcome upload_outcome;
};

} // namespace memento
