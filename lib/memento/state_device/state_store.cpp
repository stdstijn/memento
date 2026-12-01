#include "state_store.hpp"
#include "sd_card_manager.hpp"
#include "state_codec.hpp"
#include "state_sequence.hpp"

#include <Arduino.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

namespace
{

constexpr char tag[] = "StateStore";

constexpr char memento_directory[] = "/memento";
constexpr char slot_a_path[] = "/memento/state_a.bin";
constexpr char slot_b_path[] = "/memento/state_b.bin";

} // namespace

StateStore::StateStore(SDCardManager& sd_card_manager)
    : sd_card_manager(sd_card_manager)
{
}

FrameState StateStore::load()
{
    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot load state: SD card unavailable");
        return FrameState{};
    }

    const SlotResult slot_a = read_slot(Slot::A);
    const SlotResult slot_b = read_slot(Slot::B);

    const etl::optional<Slot> newest = newest_slot(slot_a, slot_b);

    if (!newest)
    {
        if (slot_a.error() == SlotError::Missing && slot_b.error() == SlotError::Missing)
        {
            ESP_LOGI(tag, "no saved state yet, using defaults");
        }
        else
        {
            ESP_LOGW(tag, "no valid state found, using defaults");
        }

        return FrameState{};
    }

    // Only one valid slot: say why the other one is not used.
    if (slot_a && !slot_b)
    {
        if (slot_b.error() == SlotError::Missing)
        {
            ESP_LOGI(tag, "slot B not written yet, using slot A");
        }
        else
        {
            ESP_LOGW(tag, "slot B invalid, using slot A");
        }
    }
    if (slot_b && !slot_a)
    {
        if (slot_a.error() == SlotError::Missing)
        {
            ESP_LOGI(tag, "slot A not written yet, using slot B");
        }
        else
        {
            ESP_LOGW(tag, "slot A invalid, using slot B");
        }
    }

    if (*newest == Slot::A)
    {
        return *slot_a;
    }

    return *slot_b;
}

bool StateStore::save(const FrameState& state)
{
    if (!sd_card_manager.is_initialized())
    {
        ESP_LOGE(tag, "cannot save state: SD card unavailable");
        return false;
    }

    const SlotResult slot_a = read_slot(Slot::A);
    const SlotResult slot_b = read_slot(Slot::B);

    // Saved progress that could not be read may still be intact, and a write built on the defaults
    // would replace it. A missing or corrupt slot is not this case: there is nothing to keep.
    const bool no_valid_slot = !slot_a && !slot_b;
    const bool slot_unreadable = (!slot_a && slot_a.error() == SlotError::Unreadable) ||
                                 (!slot_b && slot_b.error() == SlotError::Unreadable);

    if (no_valid_slot && slot_unreadable)
    {
        ESP_LOGE(tag, "state not saved: a slot could not be read, so it is kept as it is");
        return false;
    }

    // The older or an invalid slot is overwritten; the newest valid one stays as the fallback.
    Slot target_slot = Slot::A;
    std::uint32_t newest_sequence = 0;

    const etl::optional<Slot> newest = newest_slot(slot_a, slot_b);
    if (newest == Slot::A)
    {
        target_slot = Slot::B;
        newest_sequence = slot_a->sequence_number;
    }
    if (newest == Slot::B)
    {
        newest_sequence = slot_b->sequence_number;
    }

    FrameState state_to_write = state;
    state_to_write.sequence_number = newest_sequence + 1;

    ESP_LOGD(
        tag,
        "writing sequence %u to %s",
        state_to_write.sequence_number,
        slot_path(target_slot));

    if (!write_slot(target_slot, state_to_write))
    {
        ESP_LOGE(tag, "failed to save state to %s", slot_path(target_slot));
        return false;
    }

    ESP_LOGI(
        tag,
        "saved sequence %u to %s",
        state_to_write.sequence_number,
        slot_path(target_slot));

    return true;
}

StateStore::SlotResult StateStore::read_slot(Slot slot)
{
    const char* path = slot_path(slot);

    FsFile file = sd_card_manager.get_filesystem().open(path, O_RDONLY);

    if (!file)
    {
        if (sd_card_manager.get_filesystem().exists(path))
        {
            ESP_LOGW(tag, "cannot open existing state slot %s", path);
            return etl::unexpected<SlotError>(SlotError::Unreadable);
        }

        ESP_LOGD(tag, "state slot %s not found", path);
        return etl::unexpected<SlotError>(SlotError::Missing);
    }

    if (file.size() != encoded_state_size)
    {
        ESP_LOGW(
            tag,
            "%s incompatible/corrupt size %u, expected %u; progress will reset if no valid slot",
            path,
            static_cast<unsigned>(file.size()),
            static_cast<unsigned>(encoded_state_size));

        file.close();

        return etl::unexpected<SlotError>(SlotError::Corrupt);
    }

    EncodedState encoded{};

    const int bytes_read = file.read(encoded.data(), encoded.size());
    const bool closed = file.close();

    if (bytes_read != static_cast<int>(encoded.size()) || !closed)
    {
        ESP_LOGW(tag, "read/close failed on %s", path);
        return etl::unexpected<SlotError>(SlotError::Unreadable);
    }

    const etl::expected<FrameState, StateDecodeError> decoded = decode_state(encoded);

    if (!decoded)
    {
        ESP_LOGW(tag, "%s rejected: %s", path, decoded.error().c_str());
        return etl::unexpected<SlotError>(SlotError::Corrupt);
    }

    return *decoded;
}

bool StateStore::write_slot(Slot slot, const FrameState& state)
{
    const EncodedState encoded = encode_state(state);

    const char* path = slot_path(slot);

    if (!sd_card_manager.ensure_directory(memento_directory))
    {
        return false;
    }

    FsFile file = sd_card_manager.get_filesystem().open(path, O_WRONLY | O_CREAT | O_TRUNC);

    if (!file)
    {
        ESP_LOGE(tag, "cannot open %s for writing", path);
        return false;
    }

    const std::size_t bytes_written = file.write(encoded.data(), encoded.size());

    const bool synced = file.sync();
    const bool closed = file.close();

    if (!synced || !closed)
    {
        ESP_LOGE(tag, "sync/close failed for %s", path);
        return false;
    }

    if (bytes_written != encoded.size())
    {
        ESP_LOGE(
            tag,
            "wrote %u of %u bytes to %s",
            static_cast<unsigned>(bytes_written),
            static_cast<unsigned>(encoded.size()),
            path);
        return false;
    }

    const SlotResult verification = read_slot(slot);

    if (!verification || verification->sequence_number != state.sequence_number)
    {
        ESP_LOGE(tag, "read-back verification failed for %s", path);
        return false;
    }

    return true;
}

etl::optional<StateStore::Slot> StateStore::newest_slot(
    const SlotResult& slot_a,
    const SlotResult& slot_b)
{
    if (slot_a && slot_b)
    {
        if (sequence_is_newer(slot_a->sequence_number, slot_b->sequence_number))
        {
            return Slot::A;
        }

        return Slot::B;
    }
    if (slot_a)
    {
        return Slot::A;
    }
    if (slot_b)
    {
        return Slot::B;
    }

    return etl::nullopt;
}

const char* StateStore::slot_path(Slot slot)
{
    switch (slot)
    {
        case Slot::A:
        {
            return slot_a_path;
        }
        case Slot::B:
        {
            return slot_b_path;
        }
    }

    return slot_a_path;
}

} // namespace memento
