#include "image_store.hpp"
#include "display_bmp.hpp"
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
    FrameState& state)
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

    // Checked first because a sorted insert into a full collection drops the largest id.
    if (collection.full())
    {
        ESP_LOGW(tag, "collection full (%u images)", static_cast<unsigned>(max_images));
        return Unexpected(ImageStoreError::CollectionFull);
    }

    ImageEntry entry;
    entry.id.assign(id.data(), id.size());
    entry.size_bytes = display_bmp_size;
    // The device has no clock to timestamp uploads.
    entry.uploaded_at = 0;

    if (!collection.insert_sorted(entry))
    {
        ESP_LOGE(tag, "image %.*s could not be inserted", log_length(id), id.data());
        return Unexpected(ImageStoreError::CollectionFull);
    }

    const etl::optional<std::size_t> inserted_index = collection.index_of(id);
    if (!inserted_index)
    {
        ESP_LOGE(tag, "image %.*s missing after insert", log_length(id), id.data());
        return Unexpected(ImageStoreError::NotFound);
    }

    insert_into_shuffle_bag(state.shown_images, *inserted_index);
    state.collection_fingerprint = collection.fingerprint();

    ESP_LOGI(tag, "added image %.*s", log_length(id), id.data());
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

    const etl::optional<std::size_t> deleted_index = collection.remove(id);
    if (!deleted_index)
    {
        ESP_LOGE(tag, "image %.*s disappeared while removing it", log_length(id), id.data());
        return Unexpected(ImageStoreError::NotFound);
    }

    reconcile_state(state, *deleted_index, id);
    state.collection_fingerprint = collection.fingerprint();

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

    if (etl::string_view(state.next_image_id) == deleted_id)
    {
        ESP_LOGD(tag, "picked image %.*s was deleted", log_length(deleted_id), deleted_id.data());
        state.next_image_id.clear();
    }
}

} // namespace memento
