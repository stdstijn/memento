#pragma once

#include "image_manifest.hpp"
#include "memento_types.hpp"

namespace memento
{

[[nodiscard]] bool reconcile_collection(FrameState& state, const ImageManifest& manifest);

} // namespace memento
