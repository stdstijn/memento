#include "image_manager.hpp"
#include "display_bmp_loader.hpp"
#include "shuffle_bag.hpp"

#include <Arduino.h>
#include <esp_random.h>
#include <etl/random.h>

namespace memento
{

namespace
{

constexpr char tag[] = "ImageManager";

} // namespace

ImageManager::ImageManager(
    ImageManifest& manifest,
    InkplateDisplay& display,
    SDCardManager& sd_card_manager)
    : manifest(manifest),
      display(display),
      sd_card_manager(sd_card_manager)
{
}

const ImageEntry* ImageManager::get_next_image(FrameState& state)
{
    if (manifest.count() == 0)
    {
        ESP_LOGW(tag, "manifest is empty, nothing to display");
        return nullptr;
    }

    etl::random_xorshift random(esp_random());

    const etl::optional<std::size_t> next_index = draw_from_shuffle_bag(
        state.shown_images,
        manifest.count(),
        manifest.index_of(state.current_image_id),
        random);

    if (!next_index)
    {
        ESP_LOGE(tag, "shuffle bag returned no image");
        return nullptr;
    }

    const ImageEntry& entry = manifest.list()[*next_index];
    state.current_image_id = entry.id;

    ESP_LOGD(
        tag,
        "next image %s (%u of %u shown this round)",
        entry.id.c_str(),
        static_cast<unsigned>(state.shown_images.count()),
        static_cast<unsigned>(manifest.count()));

    return &entry;
}

bool ImageManager::display_image(const ImageEntry& entry)
{
    // TODO: Replace this temporary BMP path/loader with the final display-ready pixel format;
    // conversion and dithering stay in image preparation/upload, not the wake cycle.
    return display_bmp(display_image_path(entry.id).c_str(), sd_card_manager, display);
}

} // namespace memento
