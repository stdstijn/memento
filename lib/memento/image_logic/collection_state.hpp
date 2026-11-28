#pragma once

#include "image_collection.hpp"
#include "memento_types.hpp"

#include <etl/optional.h>

#include <cstddef>

namespace memento
{

[[nodiscard]] bool reconcile_collection(FrameState& state, const ImageCollection& collection);

// Takes the photo picked in the portal: returns its index and marks it shown, so the shuffle does
// not repeat it this round. The pick is cleared in every case, so it is used once; nullopt when
// none was picked or it is no longer in the collection.
[[nodiscard]] etl::optional<std::size_t> take_next_image(
    FrameState& state,
    const ImageCollection& collection);

} // namespace memento
