#include "image_manifest.hpp"

#include <etl/algorithm.h>
#include <etl/crc32.h>

namespace memento
{

ImageManifest::ImageManifest()
{
}

void ImageManifest::clear()
{
    entries.clear();
}

std::uint32_t ImageManifest::fingerprint() const
{
    etl::crc32 crc;
    crc.add(std::uint8_t{1});

    for (const auto& entry : entries)
    {
        crc.add(entry.id.begin(), entry.id.end());
        crc.add(std::uint8_t{0});
    }

    return crc.value();
}

bool ImageManifest::add(const ImageEntry& entry)
{
    if (entries.full())
    {
        return false;
    }

    entries.push_back(entry);
    return true;
}

etl::optional<std::size_t> ImageManifest::remove(etl::string_view id)
{
    const etl::optional<std::size_t> index = index_of(id);

    if (index)
    {
        entries.erase(entries.begin() + *index);
    }

    return index;
}

const ImageEntry* ImageManifest::get(etl::string_view id) const
{
    const etl::optional<std::size_t> index = index_of(id);

    if (!index)
    {
        return nullptr;
    }

    return &entries[*index];
}

etl::optional<std::size_t> ImageManifest::index_of(etl::string_view id) const
{
    const auto it = etl::ranges::find_if(
        entries,
        [&id](const ImageEntry& e) { return etl::string_view(e.id) == id; });

    if (it == entries.end())
    {
        return etl::nullopt;
    }

    return static_cast<std::size_t>(it - entries.begin());
}

bool ImageManifest::contains(etl::string_view id) const
{
    return index_of(id).has_value();
}

} // namespace memento
