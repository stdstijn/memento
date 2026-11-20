#pragma once

#include "captive_portal.hpp"
#include "image_collection.hpp"
#include "image_upload.hpp"
#include "power_manager.hpp"
#include "sd_card_manager.hpp"
#include "state_store.hpp"

#include <cstdint>

namespace memento
{

// POST /api/images: receives one multipart display BMP, publishes it and adds it to the round.
class UploadRoute
{
public:
    UploadRoute(
        CaptivePortal& captive_portal,
        ImageCollection& image_collection,
        StateStore& state_store,
        SDCardManager& sd_card_manager,
        PowerManager& power_manager);

    void register_route();

private:
    // What the upload callback found, kept for the route handler that answers after the last chunk.
    enum class UploadOutcome : std::uint8_t
    {
        None,
        Receiving,
        Published,
        InvalidName,
        DuplicateId,
        CollectionFull,
        InvalidFile,
        StorageError,
        StateNotSaved,
    };

    // Runs for every multipart chunk of POST /api/images, inside handleClient, so it feeds the
    // watchdog itself. The file is written, checked and published before the state changes.
    void receive_upload();
    void start_upload(const String& file_name);
    void append_upload(const HTTPUpload& upload);
    void finish_upload();
    void abort_upload();

    // Adds the published photo to the collection and saves the state. A failed save leaves a
    // fingerprint mismatch, so the next wake resets the round once and lists the new photo.
    [[nodiscard]] UploadOutcome register_upload();

    // Answers with the recorded outcome. Not called when the client disconnected mid-upload.
    void answer_upload();

    CaptivePortal& captive_portal;
    ImageCollection& image_collection;
    StateStore& state_store;
    PowerManager& power_manager;

    ImageUpload image_upload;
    UploadOutcome upload_outcome;
    ImageId upload_id;
    std::uint32_t upload_started_at_milliseconds;
};

} // namespace memento
