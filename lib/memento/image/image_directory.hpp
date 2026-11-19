#pragma once

#include "image_collection.hpp"

namespace memento
{

class SDCardManager;

// The display images in /memento/images/ are the collection; there is no list file on the card.
class ImageDirectory
{
public:
    ImageDirectory(SDCardManager& sd_card_manager, ImageCollection& collection);

    // Lists "<id>.bmp" files into the collection, sorted by id. Other names are ignored with a
    // warning. A missing directory is created when the card reports no error, giving an empty
    // collection. On an SD error the collection is left empty and false is returned.
    [[nodiscard]] bool load();

private:
    SDCardManager& sd_card_manager;
    ImageCollection& collection;
};

} // namespace memento
