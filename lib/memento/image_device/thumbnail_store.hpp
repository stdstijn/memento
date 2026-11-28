#pragma once

#include "image_entry.hpp"
#include "sd_card_manager.hpp"

#include <etl/span.h>
#include <etl/string_view.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

// The thumbnails in /memento/thumbs/: one upload at a time is written to "<id>.tmp" and published
// as "<id>.jpg" only when it is a plausible JPEG of bounded size. Thumbnails are not part of the
// collection, so every failure here leaves the photo as it is, only without a picture.
class ThumbnailStore
{
public:
    enum class Result : std::uint8_t
    {
        Published,
        InvalidFile,
        StorageError,
    };

    explicit ThumbnailStore(SDCardManager& sd_card_manager);

    // Creates the thumbnail directory when missing and opens "<id>.tmp", overwriting one left by an
    // earlier failed upload. The caller checks that the photo exists.
    [[nodiscard]] bool begin_upload(etl::string_view id);

    // Writes a chunk; false only on a write error, which also removes the temp file. Bytes past
    // the size limit are counted but not written, so finish_upload() reports InvalidFile.
    [[nodiscard]] bool append(etl::span<const std::uint8_t> chunk);

    // Closes and checks the temp file, then replaces "<id>.jpg" with it. Any result other than
    // Published removes the temp file.
    [[nodiscard]] Result finish_upload();

    // Closes and removes the temp file of an upload that will not finish.
    void abort_upload();

    // Removes "<id>.jpg" if it exists. Best effort: a failure is logged, and a thumbnail left
    // behind is harmless because it is replaced when the id is reused.
    void remove(etl::string_view id);

private:
    // Published here means the closed temp file is valid and may be renamed.
    [[nodiscard]] Result validate_temp_file();
    void remove_temp_file();

    SDCardManager& sd_card_manager;
    FsFile file;
    ImagePath temp_path;
    ImagePath published_path;
    std::size_t received_bytes;
    bool active;
};

} // namespace memento
