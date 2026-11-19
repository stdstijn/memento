#include "image_directory.hpp"
#include "sd_card_manager.hpp"

#include <Arduino.h>
#include <etl/array.h>
#include <etl/string_view.h>

namespace memento
{

namespace
{

constexpr char tag[] = "ImageDirectory";

constexpr char image_directory_path[] = "/memento/images";

// Backstop against a corrupt directory; leaves room for ignored files next to the images.
constexpr std::size_t max_directory_entries = 4 * max_images;

// SdFat truncates longer names. A truncated name is longer than any valid "<id>.bmp", so it is
// rejected like any other invalid name.
constexpr std::size_t file_name_buffer_size = 64;

using FileNameBuffer = etl::array<char, file_name_buffer_size>;

void add_if_image(FsFile& entry, ImageManifest& manifest)
{
    if (entry.isDir())
    {
        return;
    }

    FileNameBuffer name{};
    const std::size_t length = entry.getName(name.data(), name.size());

    const etl::optional<ImageId> id =
        image_id_from_display_file_name(etl::string_view(name.data(), length));

    if (!id)
    {
        ESP_LOGW(tag, "ignoring file: %s", name.data());
        return;
    }

    ImageEntry image;
    image.id = *id;

    if (!manifest.insert_sorted(image))
    {
        ESP_LOGW(
            tag,
            "more than %u images; keeping the first %u by id",
            static_cast<unsigned>(max_images),
            static_cast<unsigned>(max_images));
    }
}

[[nodiscard]] bool list_images(FsFile& directory, ImageManifest& manifest)
{
    FsFile entry;
    std::size_t visited = 0;

    while (entry.openNext(&directory, O_RDONLY))
    {
        ++visited;

        if (visited > max_directory_entries)
        {
            ESP_LOGE(
                tag,
                "more than %u directory entries; giving up",
                static_cast<unsigned>(max_directory_entries));
            entry.close();
            return false;
        }

        add_if_image(entry, manifest);
        entry.close();
    }

    // openNext also returns false at the end of the directory; only an error flag means failure.
    if (directory.getError() != 0)
    {
        ESP_LOGE(tag, "directory read error %u", static_cast<unsigned>(directory.getError()));
        return false;
    }

    return true;
}

} // namespace

ImageDirectory::ImageDirectory(SDCardManager& sd_card_manager, ImageManifest& manifest)
    : sd_card_manager(sd_card_manager),
      manifest(manifest)
{
}

bool ImageDirectory::load()
{
    const auto start_milliseconds = millis();

    manifest.clear();

    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot list images: SD unavailable");
        return false;
    }

    FsFile directory = sd_card_manager.get_filesystem().open(image_directory_path, O_RDONLY);

    if (!directory || !directory.isDir())
    {
        ESP_LOGE(tag, "cannot open directory %s", image_directory_path);
        directory.close();
        return false;
    }

    const bool listed = list_images(directory, manifest);
    const bool closed = directory.close();

    if (!listed || !closed)
    {
        if (!closed)
        {
            ESP_LOGE(tag, "directory close failed");
        }

        manifest.clear();
        return false;
    }

    ESP_LOGI(
        tag,
        "listed %u images in %lu ms; fingerprint=%08x",
        static_cast<unsigned>(manifest.count()),
        millis() - start_milliseconds,
        manifest.fingerprint());

    return true;
}

} // namespace memento
