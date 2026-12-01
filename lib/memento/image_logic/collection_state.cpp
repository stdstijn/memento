#include "collection_state.hpp"
#include "shuffle_bag.hpp"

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

etl::optional<std::size_t> select_next_image(
    FrameState& state,
    const ImageCollection& collection,
    etl::random_xorshift& random)
{
    if (collection.count() == 0)
    {
        return etl::nullopt;
    }

    etl::optional<std::size_t> next_index = take_next_image(state, collection);

    if (!next_index)
    {
        next_index = draw_from_shuffle_bag(
            state.shown_images,
            collection.count(),
            collection.index_of(state.current_image_id),
            random);
    }

    if (!next_index)
    {
        return etl::nullopt;
    }

    state.current_image_id = collection.list()[*next_index].id;

    return next_index;
}

bool add_image(FrameState& state, ImageCollection& collection, etl::string_view id)
{
    // A duplicate would shift the shuffle bag, and a sorted insert into a full collection drops the
    // largest id.
    if (collection.contains(id) || collection.full())
    {
        return false;
    }

    ImageEntry entry;
    entry.id.assign(id.data(), id.size());

    const bool inserted = collection.insert_sorted(entry);
    const etl::optional<std::size_t> index = collection.index_of(id);
    if (!inserted || !index)
    {
        return false;
    }

    insert_into_shuffle_bag(state.shown_images, *index);
    state.collection_fingerprint = collection.fingerprint();

    return true;
}

bool delete_image(FrameState& state, ImageCollection& collection, etl::string_view id)
{
    const etl::optional<std::size_t> index = collection.remove(id);
    if (!index)
    {
        return false;
    }

    remove_from_shuffle_bag(state.shown_images, *index);

    // The next cycle draws a fresh image from the bag.
    if (etl::string_view(state.current_image_id) == id)
    {
        state.current_image_id.clear();
    }
    if (etl::string_view(state.next_image_id) == id)
    {
        state.next_image_id.clear();
    }

    state.collection_fingerprint = collection.fingerprint();

    return true;
}

} // namespace memento
