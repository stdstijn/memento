#pragma once

#include "battery_monitor.hpp"
#include "caption_store.hpp"
#include "captive_portal.hpp"
#include "error_policy.hpp"
#include "firmware_route.hpp"
#include "image_collection.hpp"
#include "image_directory.hpp"
#include "image_entry.hpp"
#include "portal_session.hpp"
#include "power_manager.hpp"
#include "rtc_manager.hpp"
#include "sd_card_manager.hpp"
#include "state_store.hpp"
#include "thumbnail_route.hpp"
#include "thumbnail_store.hpp"
#include "upload_route.hpp"

#include <etl/optional.h>

#include <cstdint>

namespace memento
{

// The portal's HTTP routes; they work on board objects the application owns.
class PortalRoutes
{
public:
    PortalRoutes(
        CaptivePortal& captive_portal,
        ImageCollection& image_collection,
        ImageDirectory& image_directory,
        StateStore& state_store,
        SDCardManager& sd_card_manager,
        BatteryMonitor& battery_monitor,
        PowerManager& power_manager,
        RTCManager& rtc_manager,
        StatusLed& status_led,
        const FrameProblem& earlier_problem);

    void register_routes();

    // Requested once the page's Done button, Show now or a firmware update was answered; the
    // session loop then ends.
    [[nodiscard]] FinishRequest finish_request() const;

private:
    // Answers before the session ends, so the page can say that the frame goes to sleep.
    void finish_session();

    // Sets the RTC to the phone's time (POST /api/time, plain UTC seconds). The clock is read
    // first, so every portal open logs and answers how far it drifted since the last one.
    void set_clock();

    // Saves the interval between photos (POST /api/interval, plain seconds, one of
    // portal_interval_seconds). The application reads it back when the session ends, so the
    // sleep after the portal already uses it.
    void set_interval();
    void set_quiet_hours();

    // Saves the photo the next cycle shows (POST /api/next, the id as plain text); it must be in
    // the collection. Picking another replaces it.
    void pick_next_image();

    // Clears the picked photo (DELETE /api/next), so the next cycle draws from the shuffle.
    void clear_next_image();
    void show_image();
    [[nodiscard]] bool save_next_image(etl::string_view id);

    [[nodiscard]] bool reject_unknown_photo(etl::string_view id, const char* action);

    // Sends the photo's caption as UTF-8 text (GET /captions/<id>.txt), or 404 when the photo
    // or its caption is missing.
    void serve_caption();

    // Saves the photo's caption (POST /api/captions/<id>, the caption as plain UTF-8 text); an
    // empty body removes it. A caption that breaks the rule in caption_text.hpp is 400.
    void save_caption();

    // Sends the sorted ids as a JSON array in chunks, so the list needs no buffer of its own.
    void serve_image_list();

    // Reports the round as the next cycle will see it, so the state is reconciled with the
    // collection first; nothing is saved.
    void serve_status();

    // Sends one display BMP through send_file().
    void serve_image_file();

    // Sends the photo's thumbnail ("<id>.jpg") or preview ("<id>.png") from the thumbnail
    // directory, or 404 when the photo has none.
    void serve_thumbnail_file(ThumbnailStore::Kind kind);

    // Sends an open file in segment-sized writes, feeding the watchdog per write, because the
    // library's stream send has no hook and a slow client could outlast the watchdog. Closes it.
    void send_file(FsFile& file, const ImagePath& path, const char* content_type);

    // Removes the file first, then updates and saves the state. A failure before the file is gone
    // leaves both untouched; a failed save leaves a fingerprint mismatch, so the next wake resets
    // the round once instead of showing a missing photo. The thumbnail and preview go too, best
    // effort, and so does its caption.
    void delete_image();

    // Counts the free clusters and logs how long that took; nullopt when the card reports an error.
    [[nodiscard]] etl::optional<std::uint64_t> measure_sd_free_bytes();

    CaptivePortal& captive_portal;
    ImageCollection& image_collection;
    ImageDirectory& image_directory;
    StateStore& state_store;
    SDCardManager& sd_card_manager;
    BatteryMonitor& battery_monitor;
    PowerManager& power_manager;
    RTCManager& rtc_manager;
    const FrameProblem& earlier_problem;

    UploadRoute upload_route;
    FirmwareRoute firmware_route;
    ThumbnailStore thumbnail_store;
    CaptionStore caption_store;
    ThumbnailRoute thumbnail_route;
    ThumbnailRoute preview_route;

    FinishRequest requested_finish;
};

} // namespace memento
