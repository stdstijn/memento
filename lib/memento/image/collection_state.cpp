#include "collection_state.hpp"

namespace memento
{

bool reconcile_collection(FrameState& state, const ImageCollection& collection)
{
    const auto fingerprint = collection.fingerprint();

    if (state.collection_fingerprint == fingerprint)
    {
        return false;
    }

    state.shown_images.reset();

    if (!collection.contains(state.current_image_id))
    {
        state.current_image_id.clear();
    }

    state.collection_fingerprint = fingerprint;

    return true;
}

} // namespace memento
