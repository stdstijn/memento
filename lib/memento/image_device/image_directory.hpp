#pragma once

#include "image_collection.hpp"

#include <etl/string_view.h>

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

    // Removes "<id>.tmp" files left by uploads that never finished (a reset or a power loss).
    // Other names are left alone. False on an SD error or a directory too large to walk.
    [[nodiscard]] bool remove_temp_files();

    // Removes "<id>.bmp" from the card; true only when SdFat reports the removal written to the
    // card. The collection is left unchanged, so the caller updates it after a successful removal.
    [[nodiscard]] bool remove_file(etl::string_view id);

private:
    SDCardManager& sd_card_manager;
    ImageCollection& collection;
};

} // namespace memento
