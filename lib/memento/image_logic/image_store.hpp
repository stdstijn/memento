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

class ImageCollection;

struct ImageStoreError
{
    enum enum_type
    {
        InvalidId,
        DuplicateId,
        CollectionFull,
        NotFound,
    };

    ETL_DECLARE_ENUM_TYPE(ImageStoreError, std::uint8_t)
    ETL_ENUM_TYPE(InvalidId, "InvalidId")
    ETL_ENUM_TYPE(DuplicateId, "DuplicateId")
    ETL_ENUM_TYPE(CollectionFull, "CollectionFull")
    ETL_ENUM_TYPE(NotFound, "NotFound")
    ETL_END_ENUM_TYPE
};

class ImageStore
{
public:
    ImageStore(ImageCollection& collection);

    // Register a new display image in sorted position and keep `state` consistent: the new image
    // joins the current shuffle round unshown and the stored fingerprint is updated, so the next
    // wake keeps the round instead of resetting it.
    etl::expected<ImageEntry, ImageStoreError> add_image(etl::string_view id, FrameState& state);

    // Delete an image by id and keep `state` consistent with the updated collection. The stored
    // fingerprint is updated too, so the next wake keeps the shuffle round instead of resetting it.
    etl::expected<void, ImageStoreError> delete_image(etl::string_view id, FrameState& state);

private:
    // Keep the current image and shuffle bag aligned after the entry at `deleted_index` is gone
    void reconcile_state(FrameState& state, std::size_t deleted_index, etl::string_view deleted_id);

    ImageCollection& collection;
};

} // namespace memento
