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

etl::optional<std::size_t> take_next_image(FrameState& state, const ImageCollection& collection)
{
    if (state.next_image_id.empty())
    {
        return etl::nullopt;
    }

    const etl::optional<std::size_t> index = collection.index_of(state.next_image_id);
    state.next_image_id.clear();

    if (index)
    {
        state.shown_images.set(*index);
    }

    return index;
}

} // namespace memento
