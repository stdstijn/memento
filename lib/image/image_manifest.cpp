#include "image_manifest.hpp"

#include <algorithm>

namespace memento
{

ImageManifest::ImageManifest()
{
}

bool ImageManifest::load()
{
    // TODO: Load manifest from /memento/manifest.json or similar
    return true;
}

bool ImageManifest::persist()
{
    // TODO: Save manifest to /memento/manifest.json
    return true;
}

void ImageManifest::add(const ImageEntry& entry)
{
    m_entries.push_back(entry);
}

bool ImageManifest::remove(const std::string& id)
{
    auto it = std::find_if(
        m_entries.begin(),
        m_entries.end(),
        [&id](const ImageEntry& e) { return e.id == id; });

    if (it != m_entries.end())
    {
        m_entries.erase(it);
        return true;
    }
    return false;
}

const ImageEntry* ImageManifest::get(const std::string& id) const
{
    auto it = std::find_if(
        m_entries.begin(),
        m_entries.end(),
        [&id](const ImageEntry& e) { return e.id == id; });

    if (it != m_entries.end())
    {
        return &(*it);
    }
    return nullptr;
}

bool ImageManifest::contains(const std::string& id) const
{
    return get(id) != nullptr;
}

} // namespace memento
