#pragma once

#include <etl/string_view.h>

namespace memento
{

class InkplateDisplay;
class SDCardManager;

// Draws the BMP, then the note over it when the note is not empty, and refreshes the panel.
[[nodiscard]] bool display_bmp(
    const char* path,
    etl::string_view note,
    SDCardManager& sd_card_manager,
    InkplateDisplay& display);

} // namespace memento
