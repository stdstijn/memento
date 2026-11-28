#pragma once

#include "image_entry.hpp"
#include "sd_card_manager.hpp"

#include <etl/span.h>
#include <etl/string_view.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

// The thumbnails and previews in /memento/thumbs/: one upload at a time is written to "<id>.tmp"
// and published as "<id>.jpg" (thumbnail) or "<id>.png" (preview) only when it is a plausible file
// of that kind and bounded size. Neither is part of the collection, so every failure here leaves
// the photo as it is, only without a picture.
class ThumbnailStore
{
public:
    enum class Kind : std::uint8_t
    {
        Thumbnail,
        Preview,
    };

    enum class Result : std::uint8_t
    {
        Published,
        InvalidFile,
        StorageError,
    };

    explicit ThumbnailStore(SDCardManager& sd_card_manager);

    // Where a photo's file of this kind is published.
    [[nodiscard]] static ImagePath published_path_of(etl::string_view id, Kind kind);

    // Creates the thumbnail directory when missing and opens "<id>.tmp", overwriting one left by an
    // earlier failed upload. The caller checks that the photo exists.
    [[nodiscard]] bool begin_upload(etl::string_view id, Kind kind);

    // Writes a chunk; false only on a write error, which also removes the temp file. Bytes past
    // the size limit are counted but not written, so finish_upload() reports InvalidFile.
    [[nodiscard]] bool append(etl::span<const std::uint8_t> chunk);

    // Closes and checks the temp file, then replaces the published file with it. Any result other
    // than Published removes the temp file.
    [[nodiscard]] Result finish_upload();

    // Closes and removes the temp file of an upload that will not finish.
    void abort_upload();

    // Removes the photo's thumbnail and preview if they exist. Best effort: a failure is logged,
    // and a file left behind is harmless because it is replaced when the id is reused.
    void remove(etl::string_view id);

private:
    void remove_published_file(const ImagePath& path);
    // Published here means the closed temp file is valid and may be renamed.
    [[nodiscard]] Result validate_temp_file();
    void remove_temp_file();

    SDCardManager& sd_card_manager;
    FsFile file;
    ImagePath temp_path;
    ImagePath published_path;
    Kind kind;
    std::size_t received_bytes;
    bool active;
};

} // namespace memento
