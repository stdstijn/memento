#pragma once

#include "caption_text.hpp"
#include "sd_card_manager.hpp"

#include <etl/optional.h>
#include <etl/string_view.h>

namespace memento
{

// The photos' captions in /memento/captions/, one "<id>.txt" per photo holding the caption's
// UTF-8 bytes. A caption is not part of the collection, so every failure here leaves the photo as
// it is, only without a caption.
class CaptionStore
{
public:
    explicit CaptionStore(SDCardManager& sd_card_manager);

    // The photo's caption; nullopt when it has none, or when its file cannot be read or breaks
    // the caption rule (for example edited badly on a PC), so the portal offers to write it again.
    [[nodiscard]] etl::optional<CaptionText> read(etl::string_view id);

    // Writes "<id>.tmp", then replaces the caption with it, so a power loss never leaves half a
    // caption. Creates the directory when missing. False when the id or caption is invalid or the
    // card fails; the temp file is removed then.
    [[nodiscard]] bool write(etl::string_view id, etl::string_view caption);

    // Removes the photo's caption; true when it is gone, including when there was none. A failure
    // is logged, so a caller that only tidies up may ignore the result.
    bool remove(etl::string_view id);

private:
    SDCardManager& sd_card_manager;
};

} // namespace memento
