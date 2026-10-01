#pragma once

#include "image_entry.hpp"
#include "memento_types.hpp"

#include <etl/enum_type.h>
#include <etl/expected.h>
#include <etl/string_view.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

class ImageManifest;

struct ImageStoreError
{
    enum enum_type
    {
        InvalidId,
        DuplicateId,
        ManifestFull,
        NotFound,
        LastImage,
    };

    ETL_DECLARE_ENUM_TYPE(ImageStoreError, std::uint8_t)
    ETL_ENUM_TYPE(InvalidId, "InvalidId")
    ETL_ENUM_TYPE(DuplicateId, "DuplicateId")
    ETL_ENUM_TYPE(ManifestFull, "ManifestFull")
    ETL_ENUM_TYPE(NotFound, "NotFound")
    ETL_ENUM_TYPE(LastImage, "LastImage")
    ETL_END_ENUM_TYPE
};

class ImageStore
{
public:
    ImageStore(ImageManifest& manifest);

    // Register a new image whose raw and thumb files are stored at the paths derived from `id`
    etl::expected<ImageEntry, ImageStoreError> add_image(
        etl::string_view id,
        std::uint32_t size_bytes,
        std::uint32_t uploaded_at);

    // Delete an image by id and keep `state` consistent with the updated manifest
    etl::expected<void, ImageStoreError> delete_image(etl::string_view id, FrameState& state);

private:
    // Keep the current image and shuffle bag aligned after the entry at `deleted_index` is gone
    void reconcile_state(FrameState& state, std::size_t deleted_index, etl::string_view deleted_id);

    // Ensure at least one image remains
    bool guard_last_image() const;

    ImageManifest& manifest;
};

} // namespace memento
