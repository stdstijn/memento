#pragma once

#include "captive_portal.hpp"
#include "power_manager.hpp"
#include "status_led.hpp"

#include <cstdint>

namespace memento
{

// POST /api/firmware: receives one multipart firmware image and writes it to the app slot that is
// not running. The running firmware stays active until the whole image is written and checked.
class FirmwareRoute
{
public:
    FirmwareRoute(
        CaptivePortal& captive_portal,
        PowerManager& power_manager,
        StatusLed& status_led);

    void register_route();

    // True once an image was written and set to boot; the session then ends and the frame restarts.
    [[nodiscard]] bool updated() const;

private:
    // What the upload callback found, kept for the route handler that answers after the last chunk.
    enum class UpdateOutcome : std::uint8_t
    {
        None,
        Receiving,
        Written,
        NotFirmware,
        TimedOut,
        Failed,
    };

    // Runs for every multipart chunk of POST /api/firmware, inside handleClient, so it feeds the
    // watchdog itself and bounds the upload's total time.
    void receive_update();
    void start_update();
    void append_update(HTTPUpload& upload);
    void finish_update();
    void abort_update();

    // Logs the library's error and tells a file that is no firmware image from a failure of the
    // flash.
    [[nodiscard]] UpdateOutcome failed_outcome(const char* step);

    // Answers with the recorded outcome. Not called when the client disconnected mid-upload.
    void answer_update();

    // A red blink for a few seconds, then the portal's breathing again.
    void signal_failure();

    CaptivePortal& captive_portal;
    PowerManager& power_manager;
    StatusLed& status_led;

    UpdateOutcome update_outcome;
    std::uint32_t update_started_at_milliseconds;
    std::uint32_t received_bytes;
};

} // namespace memento
