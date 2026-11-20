#include "image_upload.hpp"

#include <Arduino.h>
#include <etl/algorithm.h>

namespace memento
{

namespace
{

constexpr char tag[] = "ImageUpload";

} // namespace

ImageUpload::ImageUpload(SDCardManager& sd_card_manager)
    : sd_card_manager(sd_card_manager),
      received_bytes(0),
      active(false),
      row{}
{
}

bool ImageUpload::begin(etl::string_view id)
{
    abort();

    // The id becomes a path, so anything else could name a file outside the image directory.
    if (!is_valid_image_id(id))
    {
        ESP_LOGE(tag, "not starting upload: invalid id");
        return false;
    }
    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot start upload: SD unavailable");
        return false;
    }

    temp_path = upload_temp_path(id);
    display_path = display_image_path(id);
    received_bytes = 0;

    file = sd_card_manager.get_filesystem().open(temp_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
    if (!file)
    {
        ESP_LOGE(tag, "cannot create %s", temp_path.c_str());
        return false;
    }

    active = true;
    return true;
}

bool ImageUpload::append(etl::span<const std::uint8_t> chunk)
{
    if (!active)
    {
        return false;
    }

    std::size_t writable = 0;
    if (received_bytes < display_bmp_size)
    {
        writable = etl::min(chunk.size(), display_bmp_size - received_bytes);
    }
    received_bytes += chunk.size();

    if (writable == 0)
    {
        return true;
    }

    if (file.write(chunk.data(), writable) != writable)
    {
        ESP_LOGE(
            tag,
            "write failed after %u bytes: %s",
            static_cast<unsigned>(received_bytes),
            temp_path.c_str());
        abort();
        return false;
    }

    return true;
}

ImageUpload::Result ImageUpload::finish()
{
    if (!active)
    {
        return Result::StorageError;
    }

    if (!file.close())
    {
        ESP_LOGE(tag, "close failed: %s", temp_path.c_str());
        remove_temp_file();
        return Result::StorageError;
    }

    if (received_bytes != display_bmp_size)
    {
        ESP_LOGW(
            tag,
            "rejecting upload of %u bytes; a display BMP has %u",
            static_cast<unsigned>(received_bytes),
            static_cast<unsigned>(display_bmp_size));
        remove_temp_file();
        return Result::InvalidFile;
    }

    const auto validate_start_milliseconds = millis();
    const Result validation = validate_temp_file();
    if (validation != Result::Published)
    {
        remove_temp_file();
        return validation;
    }
    ESP_LOGI(
        tag,
        "validated %s in %lu ms",
        temp_path.c_str(),
        millis() - validate_start_milliseconds);

    // Renaming fails when "<id>.bmp" already exists, so an existing photo is never replaced.
    if (!sd_card_manager.get_filesystem().rename(temp_path.c_str(), display_path.c_str()))
    {
        ESP_LOGE(tag, "cannot rename %s to %s", temp_path.c_str(), display_path.c_str());
        remove_temp_file();
        return Result::StorageError;
    }

    active = false;
    ESP_LOGI(tag, "published %s", display_path.c_str());
    return Result::Published;
}

void ImageUpload::abort()
{
    if (!active)
    {
        return;
    }

    file.close();
    remove_temp_file();
}

ImageUpload::Result ImageUpload::validate_temp_file()
{
    FsFile written = sd_card_manager.get_filesystem().open(temp_path.c_str(), O_RDONLY);
    if (!written)
    {
        ESP_LOGE(tag, "cannot reopen %s", temp_path.c_str());
        return Result::StorageError;
    }

    etl::array<std::uint8_t, bmp_header_size> header{};
    if (written.read(header.data(), header.size()) != static_cast<int>(header.size()))
    {
        ESP_LOGE(tag, "cannot read header: %s", temp_path.c_str());
        written.close();
        return Result::StorageError;
    }
    if (!is_valid_display_bmp_header({header.data(), header.size()}, written.size()))
    {
        ESP_LOGW(tag, "rejecting upload: not a 600x448 24-bit display BMP");
        written.close();
        return Result::InvalidFile;
    }

    for (std::size_t row_index = 0; row_index < photo_height_px; ++row_index)
    {
        if (written.read(row.data(), row.size()) != static_cast<int>(row.size()))
        {
            ESP_LOGE(
                tag,
                "cannot read row %u: %s",
                static_cast<unsigned>(row_index),
                temp_path.c_str());
            written.close();
            return Result::StorageError;
        }
        if (!is_display_ready_row({row.data(), row.size()}))
        {
            ESP_LOGW(
                tag,
                "rejecting upload: row %u has colors outside the palette",
                static_cast<unsigned>(row_index));
            written.close();
            return Result::InvalidFile;
        }
    }

    if (!written.close())
    {
        ESP_LOGE(tag, "close after validation failed: %s", temp_path.c_str());
        return Result::StorageError;
    }

    return Result::Published;
}

void ImageUpload::remove_temp_file()
{
    active = false;

    if (!sd_card_manager.get_filesystem().remove(temp_path.c_str()))
    {
        // Harmless: stale temp files are removed at the next portal start.
        ESP_LOGE(tag, "cannot remove %s", temp_path.c_str());
        return;
    }

    ESP_LOGI(tag, "removed %s", temp_path.c_str());
}

} // namespace memento
