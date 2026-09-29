#include "image_store.hpp"
#include "image_manifest.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "ImageStore";

} // namespace

ImageStore::ImageStore(ImageManifest& manifest)
    : manifest(manifest)
{
}

ImageEntry ImageStore::add_image(
    const std::string& raw_path,
    const std::string& thumb_path,
    std::uint32_t size_bytes)
{
    // TODO: Verify paths exist, add to manifest
    ImageEntry entry;
    entry.raw_path = raw_path;
    entry.thumb_path = thumb_path;
    entry.size_bytes = size_bytes;
    entry.uploaded_at = 0; // TODO: Use actual timestamp

    manifest.add(entry);
    return entry;
}

bool ImageStore::delete_image(const std::string& id)
{
    if (!guard_last_image())
    {
        ESP_LOGW(tag, "refusing to delete last image %s", id.c_str());
        return false;
    }

    // TODO: Delete files from SD card

    if (!manifest.remove(id))
    {
        ESP_LOGW(tag, "image %s not found in manifest", id.c_str());
        return false;
    }

    ESP_LOGI(tag, "deleted image %s", id.c_str());
    return true;
}

void ImageStore::reconcile_current_index(FrameState& state, const std::string& deleted_id)
{
    // TODO: If current image is deleted, pick next image
    if (state.current_image_id == deleted_id)
    {
        ESP_LOGD(tag, "current image %s was deleted, reselecting", deleted_id.c_str());

        if (manifest.count() > 0)
        {
            state.current_image_id = manifest.list()[0].id;
        }
        else
        {
            state.current_image_id.clear();
        }
    }
}

bool ImageStore::guard_last_image() const
{
    return manifest.count() > 1;
}

} // namespace memento
