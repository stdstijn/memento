#pragma once

#include "image_manifest.hpp"

namespace memento
{

class SDCardManager;

class ManifestRepository
{
public:
    ManifestRepository(SDCardManager& sd_card_manager, ImageManifest& manifest);

    // Loads and validates the SD manifest before replacing the in-memory collection.
    [[nodiscard]] bool load();

    // TODO: Add recoverable manifest persistence for portal uploads/deletions;
    // coordinate image-file publication and frame-state reconciliation through the application.

private:
    SDCardManager& sd_card_manager;
    ImageManifest& manifest;
    ImageManifest staging;
};

} // namespace memento
