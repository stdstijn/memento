#include "image_manager.hpp"
#include "frame_state.hpp"
#include "logging.hpp"


namespace memento
{

namespace
{

constexpr char tag[] = "ImageManager";

} // namespace

ImageManager::ImageManager(ImageManifest& manifest)
    : m_manifest(manifest)
{
}

const ImageEntry* ImageManager::get_next_image(const FrameState& current_state)
{
    if (m_manifest.count() == 0)
    {
        LOGW(tag, "manifest is empty, nothing to display");
        return nullptr;
    }

    // Simple random pick for v1 (shuffle bag to be implemented later)
    // TODO: Implement shuffle bag algorithm for better rotation

    // For now, just pick a random image
    const auto& entries = m_manifest.list();

    // Use a simple strategy: if no current image, pick first; otherwise random
    if (current_state.current_image_id.empty())
    {
        return &entries[0];
    }

    // Random pick (using a simple method; replace with better PRNG if needed)
    // TODO: Seed from a better source
    std::size_t random_idx = (entries.size() > 1) ? 1 : 0;
    return &entries[random_idx];
}

void ImageManager::display_image(const ImageEntry& entry)
{
    // TODO: Load image from entry.raw_path and display via Inkplate
}

} // namespace memento
