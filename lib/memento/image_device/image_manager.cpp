#include "image_manager.hpp"
#include "collection_state.hpp"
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
    ImageCollection& collection,
    InkplateDisplay& display,
    SDCardManager& sd_card_manager)
    : collection(collection),
      display(display),
      sd_card_manager(sd_card_manager)
{
}

const ImageEntry* ImageManager::get_next_image(FrameState& state)
{
    if (collection.count() == 0)
    {
        ESP_LOGW(tag, "collection is empty, nothing to display");
        return nullptr;
    }

    etl::optional<std::size_t> next_index = take_next_image(state, collection);

    if (next_index)
    {
        ESP_LOGI(tag, "showing the photo picked in the portal");
    }
    else
    {
        etl::random_xorshift random(esp_random());

        next_index = draw_from_shuffle_bag(
            state.shown_images,
            collection.count(),
            collection.index_of(state.current_image_id),
            random);
    }

    if (!next_index)
    {
        ESP_LOGE(tag, "shuffle bag returned no image");
        return nullptr;
    }

    const ImageEntry& entry = collection.list()[*next_index];
    state.current_image_id = entry.id;

    ESP_LOGD(
        tag,
        "next image %s (%u of %u shown this round)",
        entry.id.c_str(),
        static_cast<unsigned>(state.shown_images.count()),
        static_cast<unsigned>(collection.count()));

    return &entry;
}

bool ImageManager::display_image(const ImageEntry& entry, etl::string_view note)
{
    return display_bmp(display_image_path(entry.id).c_str(), note, sd_card_manager, display);
}

} // namespace memento
