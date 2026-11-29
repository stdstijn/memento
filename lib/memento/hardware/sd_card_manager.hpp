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

    // Creates the directory and its parents when missing; true when it exists afterwards. SdFat's
    // mkdir fails on an existing directory, so it is only called for a missing one.
    [[nodiscard]] bool ensure_directory(const char* path);

    // Replaces `path` with the finished file at `temp_path`. SdFat's rename does not replace, so an
    // existing file at `path` is removed first. On failure the temp file is left to the caller.
    [[nodiscard]] bool replace_file(const char* temp_path, const char* path);

    // Removes the file; true when it is gone, including when there was none. A failure is logged,
    // so a caller that only tidies up may ignore the result.
    bool remove_file_if_present(const char* path);

private:
    Inkplate& inkplate;

    bool initialized;
    bool power_requested;
};

} // namespace memento
