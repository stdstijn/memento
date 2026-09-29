#include "image_manager.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "ImageManager";

} // namespace

ImageManager::ImageManager(ImageManifest& manifest)
    : manifest(manifest)
{
}

const ImageEntry* ImageManager::get_next_image(const FrameState& current_state)
{
    if (manifest.count() == 0)
    {
        ESP_LOGW(tag, "manifest is empty, nothing to display");
        return nullptr;
    }

    // TODO: Replace the deterministic placeholder with a shuffle bag.
    const auto& entries = manifest.list();

    if (current_state.current_image_id.empty())
    {
        return &entries[0];
    }

    if (entries.size() == 1)
    {
        return &entries[0];
    }

    return &entries[1];
}

void ImageManager::display_image(const ImageEntry& entry)
{
    // TODO: Load image from entry.raw_path and display via Inkplate
}

} // namespace memento
