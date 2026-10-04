#include "manifest_repository.hpp"
#include "manifest_parser.hpp"
#include "sd_card_manager.hpp"

#include <Arduino.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Manifest";

constexpr char manifest_path[] = "/memento/manifest.txt";

} // namespace

ManifestRepository::ManifestRepository(SDCardManager& sd_card_manager, ImageManifest& manifest)
    : sd_card_manager(sd_card_manager),
      manifest(manifest)
{
}

bool ManifestRepository::load()
{
    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot load manifest: SD unavailable");
        return false;
    }

    auto& filesystem = sd_card_manager.get_filesystem();
    FsFile file = filesystem.open(manifest_path, O_RDONLY);
    if (!file)
    {
        if (filesystem.exists(manifest_path))
        {
            ESP_LOGE(tag, "cannot read %s", manifest_path);
        }
        else
        {
            ESP_LOGW(tag, "manifest missing: %s", manifest_path);
        }

        return false;
    }

    const auto size = file.size();
    if (size > max_manifest_size)
    {
        ESP_LOGE(tag, "manifest too large: %u bytes", static_cast<unsigned>(size));
        file.close();
        return false;
    }

    ManifestParser parser(staging);
    for (std::size_t index = 0; index < size; ++index)
    {
        const int byte = file.read();
        if (byte < 0)
        {
            ESP_LOGE(tag, "manifest short read at byte %u", static_cast<unsigned>(index));
            file.close();
            return false;
        }

        const auto result = parser.append(static_cast<char>(byte));
        if (!result)
        {
            ESP_LOGE(tag, "manifest rejected: %s", result.error().c_str());
            file.close();
            return false;
        }
    }

    const bool closed = file.close();
    const auto result = parser.finish();
    if (!result || !closed)
    {
        if (!result)
        {
            ESP_LOGE(tag, "manifest rejected: %s", result.error().c_str());
        }
        else
        {
            ESP_LOGE(tag, "manifest close failed");
        }

        return false;
    }

    manifest = staging;

    ESP_LOGI(
        tag,
        "loaded %u images; fingerprint=%08x",
        static_cast<unsigned>(manifest.count()),
        manifest.fingerprint());

    return true;
}

} // namespace memento
