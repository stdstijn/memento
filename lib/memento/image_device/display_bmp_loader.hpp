#pragma once

namespace memento
{

class InkplateDisplay;
class SDCardManager;

// Draws the BMP, then the note over it unless the note is empty (""), and refreshes the panel.
[[nodiscard]] bool display_bmp(
    const char* path,
    const char* note,
    SDCardManager& sd_card_manager,
    InkplateDisplay& display);

} // namespace memento
