#include "state_store.hpp"
#include "sd_card_manager.hpp"

#include <Arduino.h>
#include <etl/crc32.h>

#include <algorithm>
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

constexpr std::uint32_t state_magic = 0x4D454D4F; // "MEMO"
constexpr std::uint16_t state_version = 1;

constexpr std::size_t max_image_id_length = 63;
constexpr std::size_t image_id_buffer_size = max_image_id_length + 1;

struct StoredFrameState
{
    std::uint32_t magic;
    std::uint16_t version;
    std::uint16_t reserved;

    std::uint32_t sequence_number;
    std::uint32_t interval_seconds;

    std::uint8_t low_battery_hold;
    std::uint8_t reserved_bytes[3];

    char current_image_id[image_id_buffer_size];

    std::uint32_t checksum;
};

FrameState default_state()
{
    return {};
}

[[nodiscard]] std::uint32_t calculate_checksum(const std::uint8_t* data, std::size_t length)
{
    const etl::crc32 crc{data, data + length};

    return crc.value();
}

[[nodiscard]] bool sequence_is_newer(std::uint32_t lhs, std::uint32_t rhs)
{
    return static_cast<std::int32_t>(lhs - rhs) > 0;
}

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
        return default_state();
    }

    const SlotResult slot_a = read_slot(Slot::A);
    const SlotResult slot_b = read_slot(Slot::B);

    if (slot_a.is_valid && slot_b.is_valid)
    {
        if (sequence_is_newer(slot_a.state.sequence_number, slot_b.state.sequence_number))
        {
            return slot_a.state;
        }

        return slot_b.state;
    }

    if (slot_a.is_valid)
    {
        ESP_LOGW(tag, "slot B invalid, using slot A");
        return slot_a.state;
    }

    if (slot_b.is_valid)
    {
        ESP_LOGW(tag, "slot A invalid, using slot B");
        return slot_b.state;
    }

    ESP_LOGW(tag, "no valid state found, using defaults");
    return default_state();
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

    const Slot target_slot = choose_write_slot(slot_a, slot_b);

    std::uint32_t newest_sequence = 0;

    if (slot_a.is_valid)
    {
        newest_sequence = slot_a.state.sequence_number;
    }

    const bool slot_b_is_newer =
        !slot_a.is_valid || sequence_is_newer(slot_b.state.sequence_number, newest_sequence);

    if (slot_b.is_valid && slot_b_is_newer)
    {
        newest_sequence = slot_b.state.sequence_number;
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

    return true;
}

StateStore::SlotResult StateStore::read_slot(Slot slot)
{
    SlotResult result{};

    const char* path = slot_path(slot);

    FsFile file = sd_card_manager.get_filesystem().open(path, O_RDONLY);

    if (!file)
    {
        if (sd_card_manager.get_filesystem().exists(path))
        {
            ESP_LOGW(tag, "cannot open existing state slot %s", path);
        }
        else
        {
            ESP_LOGD(tag, "state slot %s not found", path);
        }

        return result;
    }

    if (file.size() != sizeof(StoredFrameState))
    {
        ESP_LOGW(
            tag,
            "%s has size %u, expected %u",
            path,
            static_cast<unsigned>(file.size()),
            static_cast<unsigned>(sizeof(StoredFrameState)));
        file.close();
        return result;
    }

    StoredFrameState stored{};

    const std::size_t bytes_read =
        file.read(reinterpret_cast<std::uint8_t*>(&stored), sizeof(stored));

    file.close();

    if (bytes_read != sizeof(stored))
    {
        ESP_LOGW(tag, "short read on %s", path);
        return result;
    }
    if (stored.magic != state_magic)
    {
        ESP_LOGW(tag, "bad magic in %s", path);
        return result;
    }
    if (stored.version != state_version)
    {
        ESP_LOGW(tag, "unsupported version %u in %s", static_cast<unsigned>(stored.version), path);
        return result;
    }

    const std::uint32_t stored_checksum = stored.checksum;
    stored.checksum = 0;

    const std::uint32_t calculated_checksum =
        calculate_checksum(reinterpret_cast<const std::uint8_t*>(&stored), sizeof(stored));

    if (stored_checksum != calculated_checksum)
    {
        ESP_LOGW(tag, "checksum mismatch in %s", path);
        return result;
    }

    stored.current_image_id[max_image_id_length] = '\0';

    result.state.current_image_id = stored.current_image_id;
    result.state.interval_seconds = stored.interval_seconds;
    result.state.sequence_number = stored.sequence_number;
    result.state.low_battery_hold = stored.low_battery_hold != 0;

    result.is_valid = true;

    return result;
}

bool StateStore::write_slot(Slot slot, const FrameState& state)
{
    StoredFrameState stored{};

    stored.magic = state_magic;
    stored.version = state_version;
    stored.sequence_number = state.sequence_number;
    stored.interval_seconds = state.interval_seconds;
    stored.low_battery_hold = static_cast<std::uint8_t>(state.low_battery_hold);

    const std::size_t image_id_length =
        std::min(state.current_image_id.length(), max_image_id_length);

    state.current_image_id.copy(stored.current_image_id, image_id_length);
    stored.current_image_id[image_id_length] = '\0';

    stored.checksum =
        calculate_checksum(reinterpret_cast<const std::uint8_t*>(&stored), sizeof(stored));

    const char* path = slot_path(slot);

    if (!sd_card_manager.get_filesystem().exists(memento_directory) &&
        !sd_card_manager.get_filesystem().mkdir(memento_directory))
    {
        ESP_LOGE(tag, "cannot create %s directory", memento_directory);
        return false;
    }

    FsFile file = sd_card_manager.get_filesystem().open(path, O_WRONLY | O_CREAT | O_TRUNC);

    if (!file)
    {
        ESP_LOGE(tag, "cannot open %s for writing", path);
        return false;
    }

    const std::size_t bytes_written =
        file.write(reinterpret_cast<const std::uint8_t*>(&stored), sizeof(stored));

    file.flush();
    file.close();

    if (bytes_written != sizeof(stored))
    {
        ESP_LOGE(
            tag,
            "wrote %u of %u bytes to %s",
            static_cast<unsigned>(bytes_written),
            static_cast<unsigned>(sizeof(stored)),
            path);
        return false;
    }

    const SlotResult verification = read_slot(slot);

    if (!verification.is_valid || verification.state.sequence_number != state.sequence_number)
    {
        ESP_LOGE(tag, "read-back verification failed for %s", path);
        return false;
    }

    return true;
}

StateStore::Slot StateStore::choose_write_slot(
    const SlotResult& slot_a,
    const SlotResult& slot_b) const
{
    if (!slot_a.is_valid)
    {
        return Slot::A;
    }
    if (!slot_b.is_valid)
    {
        return Slot::B;
    }
    if (sequence_is_newer(slot_a.state.sequence_number, slot_b.state.sequence_number))
    {
        return Slot::B;
    }

    return Slot::A;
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
