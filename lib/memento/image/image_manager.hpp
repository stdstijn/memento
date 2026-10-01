#pragma once

#include "image_entry.hpp"
#include "image_manifest.hpp"
#include "memento_types.hpp"

namespace memento
{

class ImageManager
{
public:
    ImageManager(ImageManifest& manifest);

    // Draws the next image from the shuffle bag and records it in `state`
    // (current image id and shown images). Returns nullptr if no images available.
    const ImageEntry* get_next_image(FrameState& state);

    // Display an image (delegates to display driver)
    void display_image(const ImageEntry& entry);

private:
    ImageManifest& manifest;
};

} // namespace memento
