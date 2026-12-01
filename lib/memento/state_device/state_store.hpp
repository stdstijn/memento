#pragma once

#include "memento_types.hpp"

#include <etl/expected.h>
#include <etl/optional.h>

namespace memento
{

class SDCardManager;

class StateStore
{
public:
    explicit StateStore(SDCardManager& sd_card_manager);

    FrameState load();
    bool save(const FrameState& state);

private:
    enum class Slot
    {
        A,
        B
    };

    enum class SlotError
    {
        Missing,
        Unreadable,
        Corrupt,
    };

    using SlotResult = etl::expected<FrameState, SlotError>;

    SlotResult read_slot(Slot slot);
    bool write_slot(Slot slot, const FrameState& state);

    // The slot with the newest valid state, or nothing when neither is valid. Equal sequence
    // numbers count as B being newer.
    static etl::optional<Slot> newest_slot(const SlotResult& slot_a, const SlotResult& slot_b);

    static const char* slot_path(Slot slot);

    SDCardManager& sd_card_manager;
};

} // namespace memento
