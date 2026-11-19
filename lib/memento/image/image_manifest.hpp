#pragma once

#include "image_entry.hpp"
#include "memento_types.hpp"

#include <etl/optional.h>
#include <etl/string_view.h>
#include <etl/vector.h>

#include <cstddef>

namespace memento
{

class ImageCollection
{
public:
    using Entries = etl::vector<ImageEntry, max_images>;

    ImageCollection();

    void clear();

    [[nodiscard]] std::uint32_t fingerprint() const;

    // Add an image entry, returns false if the collection is full
    [[nodiscard]] bool add(const ImageEntry& entry);

    // Insert an entry keeping entries sorted by id; an id that is already present is not added
    // again. When full, the largest id is dropped (possibly the new entry) and false is returned.
    [[nodiscard]] bool insert_sorted(const ImageEntry& entry);

    // Remove an image by id, returns the index it had if found and removed
    etl::optional<std::size_t> remove(etl::string_view id);

    // Returns a borrowed pointer, or nullptr when absent. Erasing entries or destroying the
    // collection invalidates it; appending does not reallocate this fixed-capacity vector.
    [[nodiscard]] const ImageEntry* get(etl::string_view id) const;

    // Get the collection index of an id
    [[nodiscard]] etl::optional<std::size_t> index_of(etl::string_view id) const;

    // Get list of all entries
    [[nodiscard]] const Entries& list() const
    {
        return entries;
    }

    // Get count of images
    [[nodiscard]] std::size_t count() const
    {
        return entries.size();
    }

    [[nodiscard]] bool full() const
    {
        return entries.full();
    }

    // Check if a specific id exists
    [[nodiscard]] bool contains(etl::string_view id) const;

private:
    Entries entries;
    // TODO: Add mutex for thread safety if needed
};

} // namespace memento
