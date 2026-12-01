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

// What a walk of the images directory skipped, logged once afterwards: a card with many foreign or
// surplus files would otherwise print a line each on every wake.
struct Skipped
{
    std::size_t ignored;
    std::size_t dropped;
    FileNameBuffer first_ignored;
};

void add_if_image(FsFile& entry, ImageCollection& collection, Skipped& skipped)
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
        if (skipped.ignored == 0)
        {
            skipped.first_ignored = name;
        }

        ++skipped.ignored;

        return;
    }

    ImageEntry image;
    image.id = *id;

    if (!collection.insert_sorted(image))
    {
        ++skipped.dropped;
    }
}

[[nodiscard]] bool list_images(FsFile& directory, ImageCollection& collection)
{
    FsFile entry;
    std::size_t visited = 0;
    Skipped skipped{};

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

        add_if_image(entry, collection, skipped);
        entry.close();
    }

    if (skipped.ignored > 0)
    {
        ESP_LOGW(
            tag,
            "ignored %u files that are not <id>.bmp, the first is %s",
            static_cast<unsigned>(skipped.ignored),
            skipped.first_ignored.data());
    }
    if (skipped.dropped > 0)
    {
        ESP_LOGW(
            tag,
            "more than %u images; kept the first %u by id and left out %u",
            static_cast<unsigned>(max_images),
            static_cast<unsigned>(max_images),
            static_cast<unsigned>(skipped.dropped));
    }

    // openNext also returns false at the end of the directory; only an error flag means failure.
    if (directory.getError() != 0)
    {
        ESP_LOGE(tag, "directory read error %u", static_cast<unsigned>(directory.getError()));
        return false;
    }

    return true;
}

// A removal that fails is logged and skipped: a stale temp file is never listed as a photo, and
// a new upload of the same id overwrites it.
[[nodiscard]] bool remove_temp_entries(FsFile& directory, SdFat& filesystem)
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

        FileNameBuffer name{};
        const std::size_t length = entry.getName(name.data(), name.size());
        const bool is_file = !entry.isDir();
        entry.close();

        const etl::optional<ImageId> id =
            image_id_from_upload_temp_file_name(etl::string_view(name.data(), length));

        if (!is_file || !id)
        {
            continue;
        }

        // Removing only marks the directory entry deleted, so the walk position stays valid.
        const ImagePath path = upload_temp_path(*id);

        if (!filesystem.remove(path.c_str()))
        {
            ESP_LOGW(tag, "cannot remove stale %s", path.c_str());
            continue;
        }

        ESP_LOGI(tag, "removed stale %s", path.c_str());
    }

    if (directory.getError() != 0)
    {
        ESP_LOGE(tag, "directory read error %u", static_cast<unsigned>(directory.getError()));
        return false;
    }

    return true;
}

// Opens the image directory, creating it on a card that does not have one yet.
[[nodiscard]] bool open_image_directory(SdFat& filesystem, FsFile& directory)
{
    directory = filesystem.open(image_directory_path, O_RDONLY);

    if (directory)
    {
        return true;
    }

    // A card error also makes open fail; only a card that reports none may be written to.
    if (filesystem.sdErrorCode() != 0)
    {
        ESP_LOGE(
            tag,
            "cannot open %s: SD error %u",
            image_directory_path,
            static_cast<unsigned>(filesystem.sdErrorCode()));
        return false;
    }

    if (!filesystem.mkdir(image_directory_path, true))
    {
        ESP_LOGE(tag, "cannot create %s", image_directory_path);
        return false;
    }

    ESP_LOGI(tag, "created empty %s", image_directory_path);

    directory = filesystem.open(image_directory_path, O_RDONLY);

    if (!directory)
    {
        ESP_LOGE(tag, "cannot open created %s", image_directory_path);
        return false;
    }

    return true;
}

} // namespace

ImageDirectory::ImageDirectory(SDCardManager& sd_card_manager, ImageCollection& collection)
    : sd_card_manager(sd_card_manager),
      collection(collection)
{
}

bool ImageDirectory::load()
{
    const auto start_milliseconds = millis();

    collection.clear();

    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot list images: SD unavailable");
        return false;
    }

    FsFile directory;

    if (!open_image_directory(sd_card_manager.get_filesystem(), directory))
    {
        return false;
    }

    if (!directory.isDir())
    {
        ESP_LOGE(tag, "%s is not a directory", image_directory_path);
        directory.close();
        return false;
    }

    const bool listed = list_images(directory, collection);
    const bool closed = directory.close();

    if (!listed || !closed)
    {
        if (!closed)
        {
            ESP_LOGE(tag, "directory close failed");
        }

        collection.clear();
        return false;
    }

    ESP_LOGI(
        tag,
        "listed %u images in %lu ms; fingerprint=%08x",
        static_cast<unsigned>(collection.count()),
        millis() - start_milliseconds,
        collection.fingerprint());

    return true;
}

bool ImageDirectory::remove_temp_files()
{
    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot remove temp files: SD unavailable");
        return false;
    }

    SdFat& filesystem = sd_card_manager.get_filesystem();
    FsFile directory;

    if (!open_image_directory(filesystem, directory))
    {
        return false;
    }

    if (!directory.isDir())
    {
        ESP_LOGE(tag, "%s is not a directory", image_directory_path);
        directory.close();
        return false;
    }

    const bool walked = remove_temp_entries(directory, filesystem);
    const bool closed = directory.close();

    if (!closed)
    {
        ESP_LOGE(tag, "directory close failed");
    }

    return walked && closed;
}

bool ImageDirectory::remove_file(etl::string_view id)
{
    // The id becomes a path, so anything else could name a file outside the image directory.
    if (!is_valid_image_id(id))
    {
        ESP_LOGE(tag, "not removing file: invalid id");
        return false;
    }
    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot remove image: SD unavailable");
        return false;
    }

    const ImagePath path = display_image_path(id);

    if (!sd_card_manager.get_filesystem().remove(path.c_str()))
    {
        ESP_LOGE(tag, "cannot remove %s", path.c_str());
        return false;
    }

    ESP_LOGI(tag, "removed %s", path.c_str());

    return true;
}

} // namespace memento
