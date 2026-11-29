#pragma once

#include "image_collection.hpp"
#include "image_entry.hpp"
#include "memento_types.hpp"

#include <etl/string_view.h>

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

    // Loads the image format and refreshes through the hardware display wrapper. A non-empty note
    // is drawn along the bottom edge, over the photo.
    [[nodiscard]] bool display_image(const ImageEntry& entry, etl::string_view note);

private:
    ImageCollection& collection;
    InkplateDisplay& display;
    SDCardManager& sd_card_manager;
};

} // namespace memento
