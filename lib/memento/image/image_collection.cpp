#include "image_collection.hpp"

#include <etl/algorithm.h>
#include <etl/crc32.h>

namespace memento
{

ImageCollection::ImageCollection()
{
}

void ImageCollection::clear()
{
    entries.clear();
}

std::uint32_t ImageCollection::fingerprint() const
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

bool ImageCollection::add(const ImageEntry& entry)
{
    if (entries.full())
    {
        return false;
    }

    entries.push_back(entry);
    return true;
}

bool ImageCollection::insert_sorted(const ImageEntry& entry)
{
    const etl::string_view id(entry.id);

    const auto position = etl::lower_bound(
        entries.begin(),
        entries.end(),
        id,
        [](const ImageEntry& existing, etl::string_view value)
        { return etl::string_view(existing.id) < value; });

    if (position != entries.end() && etl::string_view(position->id) == id)
    {
        return true;
    }

    if (!entries.full())
    {
        entries.insert(position, entry);
        return true;
    }

    // The fixed-capacity vector never reallocates, so position stays valid after pop_back.
    if (position != entries.end())
    {
        entries.pop_back();
        entries.insert(position, entry);
    }

    return false;
}

etl::optional<std::size_t> ImageCollection::remove(etl::string_view id)
{
    const etl::optional<std::size_t> index = index_of(id);

    if (index)
    {
        entries.erase(entries.begin() + *index);
    }

    return index;
}

const ImageEntry* ImageCollection::get(etl::string_view id) const
{
    const etl::optional<std::size_t> index = index_of(id);

    if (!index)
    {
        return nullptr;
    }

    return &entries[*index];
}

etl::optional<std::size_t> ImageCollection::index_of(etl::string_view id) const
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

bool ImageCollection::contains(etl::string_view id) const
{
    return index_of(id).has_value();
}

} // namespace memento
