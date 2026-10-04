#pragma once

#include <Inkplate.h>

namespace memento
{

class SDCardManager
{
public:
    explicit SDCardManager(Inkplate& inkplate);

    // Power up the SD card and mount its filesystem.
    // Must be called after the Inkplate itself has been initialized.
    // Returns true if initialization successful
    bool initialize();

    // Get reference to the SD filesystem
    SdFat& get_filesystem();

    // Sleep the SD card (power-saving)
    void sleep();

    // Check if SD card is initialized
    [[nodiscard]] bool is_initialized() const;

private:
    Inkplate& inkplate;

    bool initialized;
    bool power_requested;
};

} // namespace memento
