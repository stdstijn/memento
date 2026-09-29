#pragma once

#include "memento_types.hpp"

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

    struct SlotResult
    {
        bool is_valid = false;
        FrameState state;
    };

    SlotResult read_slot(Slot slot);
    bool write_slot(Slot slot, const FrameState& state);

    Slot choose_write_slot(const SlotResult& slot_a, const SlotResult& slot_b) const;

    static const char* slot_path(Slot slot);

    SDCardManager& sd_card_manager;
};

} // namespace memento
