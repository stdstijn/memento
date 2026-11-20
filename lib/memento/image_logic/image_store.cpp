#include "image_store.hpp"
#include "image_collection.hpp"
#include "shuffle_bag.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "ImageStore";

using Unexpected = etl::unexpected<ImageStoreError>;

[[nodiscard]] int log_length(etl::string_view text)
{
    return static_cast<int>(text.size());
}

} // namespace

ImageStore::ImageStore(ImageCollection& collection)
    : collection(collection)
{
}

etl::expected<ImageEntry, ImageStoreError> ImageStore::add_image(
    etl::string_view id,
    std::uint32_t size_bytes,
    std::uint32_t uploaded_at)
{
    if (!is_valid_image_id(id))
    {
        ESP_LOGW(tag, "rejecting invalid image id '%.*s'", log_length(id), id.data());
        return Unexpected(ImageStoreError::InvalidId);
    }

    if (collection.contains(id))
    {
        ESP_LOGW(tag, "image %.*s already exists", log_length(id), id.data());
        return Unexpected(ImageStoreError::DuplicateId);
    }

    // TODO: Portal: write the display image file first, then update the stored collection
    // fingerprint so the next wake keeps the shuffle round.
    ImageEntry entry;
    entry.id.assign(id.data(), id.size());
    entry.size_bytes = size_bytes;
    entry.uploaded_at = uploaded_at;

    if (!collection.add(entry))
    {
        ESP_LOGW(tag, "collection full (%u images)", static_cast<unsigned>(max_images));
        return Unexpected(ImageStoreError::CollectionFull);
    }

    return entry;
}

etl::expected<void, ImageStoreError> ImageStore::delete_image(
    etl::string_view id,
    FrameState& state)
{
    if (!collection.contains(id))
    {
        ESP_LOGW(tag, "image %.*s not found in collection", log_length(id), id.data());
        return Unexpected(ImageStoreError::NotFound);
    }

    if (!guard_last_image())
    {
        ESP_LOGW(tag, "refusing to delete last image %.*s", log_length(id), id.data());
        return Unexpected(ImageStoreError::LastImage);
    }

    // TODO: Portal: delete the display image file and update the stored collection fingerprint.

    const etl::optional<std::size_t> deleted_index = collection.remove(id);
    if (!deleted_index)
    {
        ESP_LOGE(tag, "image %.*s disappeared while removing it", log_length(id), id.data());
        return Unexpected(ImageStoreError::NotFound);
    }

    reconcile_state(state, *deleted_index, id);

    ESP_LOGI(tag, "deleted image %.*s", log_length(id), id.data());
    return {};
}

void ImageStore::reconcile_state(
    FrameState& state,
    std::size_t deleted_index,
    etl::string_view deleted_id)
{
    remove_from_shuffle_bag(state.shown_images, deleted_index);

    if (etl::string_view(state.current_image_id) == deleted_id)
    {
        // The next cycle draws a fresh image from the bag.
        ESP_LOGD(tag, "current image %.*s was deleted", log_length(deleted_id), deleted_id.data());
        state.current_image_id.clear();
    }
}

bool ImageStore::guard_last_image() const
{
    return collection.count() > 1;
}

} // namespace memento
