#include "caption_store.hpp"
#include "image_entry.hpp"

#include <Arduino.h>
#include <etl/array.h>

namespace memento
{

namespace
{

constexpr char tag[] = "CaptionStore";

constexpr char caption_directory_path[] = "/memento/captions";

} // namespace

CaptionStore::CaptionStore(SDCardManager& sd_card_manager)
    : sd_card_manager(sd_card_manager)
{
}

etl::optional<CaptionText> CaptionStore::read(etl::string_view id)
{
    // The id becomes a path, so anything else could name a file outside the caption directory.
    if (!is_valid_image_id(id) || !sd_card_manager.is_initialized())
    {
        return etl::nullopt;
    }

    const ImagePath path = caption_path(id);
    FsFile file = sd_card_manager.get_filesystem().open(path.c_str(), O_RDONLY);
    if (!file)
    {
        return etl::nullopt;
    }

    const std::uint64_t size = file.size();
    if (size == 0 || size > max_caption_bytes)
    {
        ESP_LOGW(tag, "ignoring %s: %u bytes", path.c_str(), static_cast<unsigned>(size));
        file.close();
        return etl::nullopt;
    }

    etl::array<char, max_caption_bytes> buffer{};
    const int bytes_read = file.read(buffer.data(), static_cast<std::size_t>(size));
    file.close();

    if (bytes_read != static_cast<int>(size))
    {
        ESP_LOGE(tag, "cannot read %s", path.c_str());
        return etl::nullopt;
    }

    const etl::string_view text(buffer.data(), static_cast<std::size_t>(size));
    if (!is_valid_caption(text))
    {
        ESP_LOGW(tag, "ignoring %s: not a valid caption", path.c_str());
        return etl::nullopt;
    }

    return CaptionText(text.begin(), text.end());
}

bool CaptionStore::write(etl::string_view id, etl::string_view caption)
{
    if (!is_valid_image_id(id) || !is_valid_caption(caption))
    {
        ESP_LOGE(tag, "not writing caption: invalid id or caption");
        return false;
    }
    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot write caption: SD unavailable");
        return false;
    }

    SdFat& filesystem = sd_card_manager.get_filesystem();

    // SdFat's mkdir fails on an existing directory, so it is only called when one is missing.
    if (!filesystem.exists(caption_directory_path))
    {
        if (!filesystem.mkdir(caption_directory_path, true))
        {
            ESP_LOGE(tag, "cannot create %s", caption_directory_path);
            return false;
        }
        ESP_LOGI(tag, "created %s", caption_directory_path);
    }

    const ImagePath temp_path = caption_temp_path(id);
    const ImagePath path = caption_path(id);

    FsFile file = filesystem.open(temp_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC);
    if (!file)
    {
        ESP_LOGE(tag, "cannot create %s", temp_path.c_str());
        return false;
    }

    const std::size_t written = file.write(caption.data(), caption.size());
    const bool closed = file.close();
    if (written != caption.size() || !closed)
    {
        ESP_LOGE(tag, "cannot write %s", temp_path.c_str());
        filesystem.remove(temp_path.c_str());
        return false;
    }

    // SdFat's rename fails when the target exists, so an older caption goes first.
    if (filesystem.exists(path.c_str()) && !filesystem.remove(path.c_str()))
    {
        ESP_LOGE(tag, "cannot replace %s", path.c_str());
        filesystem.remove(temp_path.c_str());
        return false;
    }

    if (!filesystem.rename(temp_path.c_str(), path.c_str()))
    {
        ESP_LOGE(tag, "cannot rename %s to %s", temp_path.c_str(), path.c_str());
        filesystem.remove(temp_path.c_str());
        return false;
    }

    ESP_LOGI(tag, "saved %s (%u bytes)", path.c_str(), static_cast<unsigned>(caption.size()));
    return true;
}

bool CaptionStore::remove(etl::string_view id)
{
    if (!is_valid_image_id(id) || !sd_card_manager.is_initialized())
    {
        return false;
    }

    SdFat& filesystem = sd_card_manager.get_filesystem();
    const ImagePath path = caption_path(id);

    if (!filesystem.exists(path.c_str()))
    {
        return true;
    }
    if (!filesystem.remove(path.c_str()))
    {
        ESP_LOGE(tag, "cannot remove %s", path.c_str());
        return false;
    }

    ESP_LOGI(tag, "removed %s", path.c_str());
    return true;
}

} // namespace memento
