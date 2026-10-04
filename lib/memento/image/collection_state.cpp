#include "collection_state.hpp"

namespace memento
{

bool reconcile_collection(FrameState& state, const ImageManifest& manifest)
{
    const auto fingerprint = manifest.fingerprint();

    if (state.manifest_fingerprint == fingerprint)
    {
        return false;
    }

    state.shown_images.reset();

    if (!manifest.contains(state.current_image_id))
    {
        state.current_image_id.clear();
    }

    state.manifest_fingerprint = fingerprint;

    return true;
}

} // namespace memento
