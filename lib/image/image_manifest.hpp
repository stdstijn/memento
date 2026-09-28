#pragma once

#include "image_entry.hpp"

#include <string>
#include <vector>

namespace memento
{

class ImageManifest
{
public:
    ImageManifest();

    // Load manifest from SD card
    bool load();

    // Persist manifest to SD card
    bool persist();

    // Add an image entry
    void add(const ImageEntry& entry);

    // Remove an image by id, returns true if found and removed
    bool remove(const std::string& id);

    // Get entry by id, returns nullptr if not found
    const ImageEntry* get(const std::string& id) const;

    // Get list of all entries
    const std::vector<ImageEntry>& list() const
    {
        return m_entries;
    }

    // Get count of images
    [[nodiscard]] std::size_t count() const
    {
        return m_entries.size();
    }

    // Check if a specific id exists
    [[nodiscard]] bool contains(const std::string& id) const;

private:
    std::vector<ImageEntry> m_entries;
    // TODO: Add mutex for thread safety if needed
};

} // namespace memento
