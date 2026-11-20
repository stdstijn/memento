#pragma once

#include "image_collection.hpp"
#include "image_entry.hpp"
#include "memento_types.hpp"

namespace memento
{

class InkplateDisplay;
class SDCardManager;

class ImageManager
{
public:
    ImageManager(
        ImageCollection& collection,
        InkplateDisplay& display,
        SDCardManager& sd_card_manager);

    // Draws the next image from the shuffle bag and records it in `state`
    // (current image id and shown images). Returns nullptr if no images available.
    const ImageEntry* get_next_image(FrameState& state);

    // Loads the image format and refreshes through the hardware display wrapper.
    [[nodiscard]] bool display_image(const ImageEntry& entry);

private:
    ImageCollection& collection;
    InkplateDisplay& display;
    SDCardManager& sd_card_manager;
};

} // namespace memento
