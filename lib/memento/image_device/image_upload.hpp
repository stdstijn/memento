#pragma once

#include "display_bmp.hpp"
#include "image_entry.hpp"
#include "sd_card_manager.hpp"

#include <etl/array.h>
#include <etl/span.h>
#include <etl/string_view.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

// Writes one uploaded display image to "<id>.tmp" and publishes it as "<id>.bmp" only when the
// whole file is a valid display BMP, so a failed upload never leaves a half-written photo.
// Every failure removes the temp file; one left by a reset is removed at the next portal start.
class ImageUpload
{
public:
    enum class Result : std::uint8_t
    {
        Published,
        InvalidFile,
        StorageError,
    };

    explicit ImageUpload(SDCardManager& sd_card_manager);

    // Opens "<id>.tmp", overwriting one left by an earlier failed upload of the same id.
    [[nodiscard]] bool begin(etl::string_view id);

    // Writes a chunk; false only on a write error, which also removes the temp file. Bytes past
    // the display BMP size are counted but not written, so finish() reports InvalidFile.
    [[nodiscard]] bool append(etl::span<const std::uint8_t> chunk);

    // Closes the temp file, reads it back to check the size, header and every row, then renames
    // it to "<id>.bmp". Any result other than Published removes the temp file.
    [[nodiscard]] Result finish();

    // Closes and removes the temp file of an upload that will not finish.
    void abort();

private:
    // Published here means the closed temp file is valid and may be renamed.
    [[nodiscard]] Result validate_temp_file();
    void remove_temp_file();

    SDCardManager& sd_card_manager;
    FsFile file;
    ImagePath temp_path;
    ImagePath display_path;
    std::size_t received_bytes;
    bool active;
    // A member, not a local, to keep the upload callback's stack use small.
    etl::array<std::uint8_t, bmp_row_size> row;
};

} // namespace memento
