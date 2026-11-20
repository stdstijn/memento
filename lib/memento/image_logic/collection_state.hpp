#pragma once

#include "image_collection.hpp"
#include "memento_types.hpp"

namespace memento
{

[[nodiscard]] bool reconcile_collection(FrameState& state, const ImageCollection& collection);

} // namespace memento
