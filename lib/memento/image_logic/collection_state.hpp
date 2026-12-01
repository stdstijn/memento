#pragma once

#include "image_collection.hpp"
#include "memento_types.hpp"

#include <etl/optional.h>
#include <etl/string_view.h>

#include <cstddef>

namespace memento
{

// Compares the collection's fingerprint with the saved one. When they differ, the shuffle round
// starts again, the current id is cleared if that photo is gone, and the fingerprint is saved in
// `state`. True when it changed anything.
[[nodiscard]] bool reconcile_collection(FrameState& state, const ImageCollection& collection);

// Takes the photo picked in the portal: returns its index and marks it shown, so the shuffle does
// not repeat it this round. The pick is cleared in every case, so it is used once; nullopt when
// none was picked or it is no longer in the collection.
[[nodiscard]] etl::optional<std::size_t> take_next_image(
    FrameState& state,
    const ImageCollection& collection);

// Registers a new photo in sorted position and keeps `state` consistent: it joins the current
// shuffle round unshown and the stored fingerprint follows, so the next wake keeps the round. The
// id must already be valid. False, with nothing changed, when it is already present or the
// collection is full.
[[nodiscard]] bool add_image(FrameState& state, ImageCollection& collection, etl::string_view id);

// Removes a photo and keeps `state` consistent: its shuffle bit goes, the current or picked photo
// is cleared when it was this one, and the fingerprint follows. False when it is not in the
// collection.
[[nodiscard]] bool delete_image(
    FrameState& state,
    ImageCollection& collection,
    etl::string_view id);

} // namespace memento
