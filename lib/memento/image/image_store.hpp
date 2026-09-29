#pragma once

#include "image_entry.hpp"
#include "memento_types.hpp"

#include <string>

namespace memento
{

class ImageManifest;

class ImageStore
{
public:
    ImageStore(ImageManifest& manifest);

    // Add a new image (raw + thumb) and return the entry
    // Returns empty entry if addition fails
    ImageEntry add_image(
        const std::string& raw_path,
        const std::string& thumb_path,
        std::uint32_t size_bytes);

    // Delete an image by id
    bool delete_image(const std::string& id);

private:
    // Reconcile the current image pointer if the current image is deleted
    void reconcile_current_index(FrameState& state, const std::string& deleted_id);

    // Ensure at least one image remains
    bool guard_last_image() const;

    ImageManifest& manifest;
};

} // namespace memento
