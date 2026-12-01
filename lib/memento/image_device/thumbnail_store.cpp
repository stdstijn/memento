#include "thumbnail_store.hpp"
#include "thumbnail.hpp"

#include <Arduino.h>
#include <etl/algorithm.h>
#include <etl/array.h>

namespace memento
{

namespace
{

constexpr char tag[] = "ThumbnailStore";

constexpr char thumbnail_directory_path[] = "/memento/thumbs";

[[nodiscard]] std::uint64_t max_size_of(ThumbnailStore::Kind kind)
{
    if (kind == ThumbnailStore::Kind::Preview)
    {
        return max_preview_size;
    }

    return max_thumbnail_size;
}

} // namespace

ThumbnailStore::ThumbnailStore(SDCardManager& sd_card_manager)
    : sd_card_manager(sd_card_manager),
      kind(Kind::Thumbnail),
      received_bytes(0),
      active(false)
{
}

ImagePath ThumbnailStore::published_path_of(etl::string_view id, Kind kind)
{
    if (kind == Kind::Preview)
    {
        return preview_path(id);
    }

    return thumbnail_path(id);
}

bool ThumbnailStore::begin_upload(etl::string_view id, Kind upload_kind)
{
    abort_upload();

    // The id becomes a path, so anything else could name a file outside the thumbnail directory.
    if (!is_valid_image_id(id))
    {
        ESP_LOGE(tag, "not starting thumbnail upload: invalid id");
        return false;
    }
    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot start thumbnail upload: SD unavailable");
        return false;
    }

    if (!sd_card_manager.ensure_directory(thumbnail_directory_path))
    {
        return false;
    }

    kind = upload_kind;
    temp_path = thumbnail_temp_path(id);
    published_path = published_path_of(id, kind);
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

bool ThumbnailStore::append(etl::span<const std::uint8_t> chunk)
{
    if (!active)
    {
        return false;
    }

    const std::uint64_t max_size = max_size_of(kind);
    std::size_t writable = 0;
    if (received_bytes < max_size)
    {
        writable = etl::min<std::size_t>(chunk.size(), max_size - received_bytes);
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
        abort_upload();
        return false;
    }

    return true;
}

ThumbnailStore::Result ThumbnailStore::finish_upload()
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

    if (received_bytes > max_size_of(kind))
    {
        ESP_LOGW(
            tag,
            "rejecting %s of %u bytes; the limit is %u",
            published_path.c_str(),
            static_cast<unsigned>(received_bytes),
            static_cast<unsigned>(max_size_of(kind)));
        remove_temp_file();
        return Result::InvalidFile;
    }

    const Result validation = validate_temp_file();
    if (validation != Result::Published)
    {
        remove_temp_file();
        return validation;
    }

    if (!sd_card_manager.replace_file(temp_path.c_str(), published_path.c_str()))
    {
        remove_temp_file();
        return Result::StorageError;
    }

    active = false;
    ESP_LOGI(
        tag,
        "published %s (%u bytes)",
        published_path.c_str(),
        static_cast<unsigned>(received_bytes));
    return Result::Published;
}

void ThumbnailStore::abort_upload()
{
    if (!active)
    {
        return;
    }

    file.close();
    remove_temp_file();
}

void ThumbnailStore::remove(etl::string_view id)
{
    if (!is_valid_image_id(id) || !sd_card_manager.is_initialized())
    {
        return;
    }

    sd_card_manager.remove_file_if_present(thumbnail_path(id).c_str());
    sd_card_manager.remove_file_if_present(preview_path(id).c_str());
}

ThumbnailStore::Result ThumbnailStore::validate_temp_file()
{
    FsFile written = sd_card_manager.get_filesystem().open(temp_path.c_str(), O_RDONLY);
    if (!written)
    {
        ESP_LOGE(tag, "cannot reopen %s", temp_path.c_str());
        return Result::StorageError;
    }

    const std::uint64_t file_size = written.size();

    // The buffers fit the longer PNG markers; a thumbnail uses only the JPEG markers' length.
    static_assert(png_start_marker_size >= jpeg_start_marker_size);
    static_assert(png_end_marker_size >= jpeg_end_marker_size);
    etl::array<std::uint8_t, png_start_marker_size> start_buffer{};
    etl::array<std::uint8_t, png_end_marker_size> end_buffer{};
    etl::span<std::uint8_t> first_bytes(start_buffer.data(), jpeg_start_marker_size);
    etl::span<std::uint8_t> last_bytes(end_buffer.data(), jpeg_end_marker_size);
    if (kind == Kind::Preview)
    {
        first_bytes = {start_buffer.data(), png_start_marker_size};
        last_bytes = {end_buffer.data(), png_end_marker_size};
    }

    // A file too short for both markers is rejected by the check below without reading it.
    if (file_size >= first_bytes.size() + last_bytes.size())
    {
        bool read_ok = written.read(first_bytes.data(), first_bytes.size()) ==
                       static_cast<int>(first_bytes.size());
        read_ok = read_ok && written.seekSet(file_size - last_bytes.size());
        read_ok = read_ok && written.read(last_bytes.data(), last_bytes.size()) ==
                                 static_cast<int>(last_bytes.size());

        if (!read_ok)
        {
            ESP_LOGE(tag, "cannot read %s", temp_path.c_str());
            written.close();
            return Result::StorageError;
        }
    }

    written.close();

    bool valid = is_valid_thumbnail(first_bytes, last_bytes, file_size);
    if (kind == Kind::Preview)
    {
        valid = is_valid_preview(first_bytes, last_bytes, file_size);
    }

    if (!valid)
    {
        ESP_LOGW(
            tag,
            "rejecting %s: not a plausible file of at most %u bytes",
            published_path.c_str(),
            static_cast<unsigned>(max_size_of(kind)));
        return Result::InvalidFile;
    }

    return Result::Published;
}

void ThumbnailStore::remove_temp_file()
{
    active = false;

    if (!sd_card_manager.get_filesystem().remove(temp_path.c_str()))
    {
        // Harmless: a temp file is never served. A later upload of this id overwrites it; the page
        // uploads each picture once, so without a manual retry it stays until the photo is deleted.
        ESP_LOGW(tag, "cannot remove %s", temp_path.c_str());
        return;
    }

    ESP_LOGI(tag, "removed %s", temp_path.c_str());
}

} // namespace memento
