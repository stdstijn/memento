#pragma once

namespace memento
{

class InkplateDisplay;
class SDCardManager;

[[nodiscard]] bool display_bmp(
    const char* path,
    SDCardManager& sd_card_manager,
    InkplateDisplay& display);

} // namespace memento
