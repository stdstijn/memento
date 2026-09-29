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

    // Get the next image to display based on current state
    // Returns nullptr if no images available
    const ImageEntry* get_next_image(const FrameState& current_state);

    // Display an image (delegates to display driver)
    void display_image(const ImageEntry& entry);

private:
    ImageManifest& manifest;
};

} // namespace memento
