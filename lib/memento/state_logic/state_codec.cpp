#include "state_codec.hpp"

#include <etl/algorithm.h>
#include <etl/byte_stream.h>
#include <etl/crc32.h>
#include <etl/endianness.h>

namespace memento
{

namespace
{

using StoredImageId = etl::array<char, max_image_id_length + 1>;
using StoredShownImages = etl::array<std::uint8_t, max_images / 8>;
using StoredTimeZoneRule = etl::array<char, max_time_zone_rule_length + 1>;

constexpr std::uint8_t hours_per_day = 24;

// Zero bytes that keep the next field aligned, so StoredState has no hidden padding and its size
// matches the record. The decoder rejects a record in which any of them is not zero.
template <std::size_t Size> using ReservedBytes = etl::array<std::uint8_t, Size>;

// The state record exactly as it appears on disk: field order is byte order (see the table in
// state_codec.hpp). It is never copied to disk as raw memory; write_record/read_record serialise
// it field by field in little-endian, so padding and host byte order do not matter.
struct StoredState
{
    std::uint32_t magic = state_magic;
    std::uint16_t version = state_version;
    ReservedBytes<2> reserved_after_version{};

    std::uint32_t sequence_number = 0;
    std::uint32_t interval_seconds = 0;

    std::uint8_t low_battery_hold = 0;
    std::uint8_t quiet_start_hour = 0;
    std::uint8_t quiet_end_hour = 0;
    ReservedBytes<1> reserved_after_quiet_hours{};

    StoredImageId current_image_id{}; // NUL terminated, zero padded
    ReservedBytes<3> reserved_after_image_id{};

    StoredImageId next_image_id{}; // NUL terminated, zero padded; empty for none
    ReservedBytes<3> reserved_after_next_image_id{};

    StoredShownImages shown_images{}; // bit i = byte i/8, bit i%8
    ReservedBytes<3> reserved_after_shown_images{};

    StoredTimeZoneRule time_zone_rule{}; // NUL terminated, zero padded

    std::uint32_t collection_fingerprint = 0;

    std::uint32_t checksum = 0; // CRC-32 of every byte before this field
};

static_assert(
    max_images % 8 == 0,
    "shown_images must encode to whole bytes; max_images must be a multiple of 8");
static_assert(
    sizeof(StoredState) == encoded_state_size,
    "StoredState no longer matches encoded_state_size; update the format table");

constexpr std::size_t checksum_offset = encoded_state_size - sizeof(StoredState::checksum);

[[nodiscard]] EncodedState write_record(const StoredState& record)
{
    EncodedState encoded{};

    etl::byte_stream_writer writer(encoded.data(), encoded.size(), etl::endian::little);

    writer.write_unchecked(record.magic);
    writer.write_unchecked(record.version);
    writer.write_unchecked(
        record.reserved_after_version.data(),
        record.reserved_after_version.size());

    writer.write_unchecked(record.sequence_number);
    writer.write_unchecked(record.interval_seconds);

    writer.write_unchecked(record.low_battery_hold);
    writer.write_unchecked(record.quiet_start_hour);
    writer.write_unchecked(record.quiet_end_hour);
    writer.write_unchecked(
        record.reserved_after_quiet_hours.data(),
        record.reserved_after_quiet_hours.size());

    writer.write_unchecked(record.current_image_id.data(), record.current_image_id.size());
    writer.write_unchecked(
        record.reserved_after_image_id.data(),
        record.reserved_after_image_id.size());
    writer.write_unchecked(record.next_image_id.data(), record.next_image_id.size());
    writer.write_unchecked(
        record.reserved_after_next_image_id.data(),
        record.reserved_after_next_image_id.size());
    writer.write_unchecked(record.shown_images.data(), record.shown_images.size());
    writer.write_unchecked(
        record.reserved_after_shown_images.data(),
        record.reserved_after_shown_images.size());
    writer.write_unchecked(record.time_zone_rule.data(), record.time_zone_rule.size());
    writer.write_unchecked(record.collection_fingerprint);

    writer.write_unchecked(record.checksum);

    return encoded;
}

[[nodiscard]] StoredState read_record(const EncodedState& encoded)
{
    etl::byte_stream_reader reader(encoded.data(), encoded.size(), etl::endian::little);

    StoredState record;

    const auto read_array = [&reader](auto& destination)
    {
        const etl::span<const std::uint8_t> bytes =
            reader.read_unchecked<std::uint8_t>(destination.size());

        etl::copy(bytes.begin(), bytes.end(), destination.begin());
    };

    record.magic = reader.read_unchecked<std::uint32_t>();
    record.version = reader.read_unchecked<std::uint16_t>();
    read_array(record.reserved_after_version);

    record.sequence_number = reader.read_unchecked<std::uint32_t>();
    record.interval_seconds = reader.read_unchecked<std::uint32_t>();

    record.low_battery_hold = reader.read_unchecked<std::uint8_t>();
    record.quiet_start_hour = reader.read_unchecked<std::uint8_t>();
    record.quiet_end_hour = reader.read_unchecked<std::uint8_t>();
    read_array(record.reserved_after_quiet_hours);

    read_array(record.current_image_id);
    read_array(record.reserved_after_image_id);
    read_array(record.next_image_id);
    read_array(record.reserved_after_next_image_id);
    read_array(record.shown_images);
    read_array(record.reserved_after_shown_images);
    read_array(record.time_zone_rule);
    record.collection_fingerprint = reader.read_unchecked<std::uint32_t>();

    record.checksum = reader.read_unchecked<std::uint32_t>();

    return record;
}

[[nodiscard]] std::uint32_t checksum_of(const EncodedState& encoded)
{
    return etl::crc32{encoded.begin(), encoded.begin() + checksum_offset}.value();
}

// The bitset keeps bit i in byte i / 8 under mask 1 << (i % 8), which is the layout on the card
// (see state_codec.hpp), so its buffer is copied as it is.
static_assert(sizeof(ShownImages::element_type) == 1, "the card stores the bitset byte by byte");
static_assert(
    ShownImages::span_type::extent == max_images / 8,
    "the bitset buffer and the shown_images field differ in size");

[[nodiscard]] StoredShownImages pack_bits(const ShownImages& shown)
{
    StoredShownImages bytes{};

    etl::copy(shown.span().begin(), shown.span().end(), bytes.begin());

    return bytes;
}

[[nodiscard]] ShownImages unpack_bits(const StoredShownImages& bytes)
{
    ShownImages shown;

    etl::copy(bytes.begin(), bytes.end(), shown.span().begin());

    return shown;
}

[[nodiscard]] StoredState to_record(const FrameState& state)
{
    StoredState record;

    record.sequence_number = state.sequence_number;
    record.collection_fingerprint = state.collection_fingerprint;
    record.interval_seconds = state.interval_seconds;

    record.low_battery_hold = state.low_battery_hold;
    record.quiet_start_hour = state.quiet_start_hour;
    record.quiet_end_hour = state.quiet_end_hour;

    etl::ranges::copy(state.current_image_id, record.current_image_id.begin());
    etl::ranges::copy(state.next_image_id, record.next_image_id.begin());
    etl::ranges::copy(state.time_zone_rule, record.time_zone_rule.begin());

    record.shown_images = pack_bits(state.shown_images);

    return record;
}

[[nodiscard]] FrameState from_record(const StoredState& record)
{
    FrameState state;

    state.sequence_number = record.sequence_number;
    state.collection_fingerprint = record.collection_fingerprint;
    state.interval_seconds = record.interval_seconds;

    state.low_battery_hold = record.low_battery_hold != 0;
    state.quiet_start_hour = record.quiet_start_hour;
    state.quiet_end_hour = record.quiet_end_hour;

    state.current_image_id.assign(record.current_image_id.data());
    state.next_image_id.assign(record.next_image_id.data());
    state.time_zone_rule.assign(record.time_zone_rule.data());

    state.shown_images = unpack_bits(record.shown_images);

    return state;
}

// The characters before the terminator; a stored id is used in paths and the portal's JSON, and
// a stored rule in the portal's JSON and the TZ variable.
template <typename StoredText, typename IsAllowed>
[[nodiscard]] bool holds_only(const StoredText& text, IsAllowed is_allowed)
{
    for (const char character : text)
    {
        if (character == '\0')
        {
            return true;
        }
        if (!is_allowed(character))
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool has_valid_fields(const StoredState& record)
{
    const auto is_zero = [](std::uint8_t byte)
    {
        return byte == 0;
    };

    const bool reserved_are_zero =
        etl::ranges::all_of(record.reserved_after_version, is_zero) &&
        etl::ranges::all_of(record.reserved_after_quiet_hours, is_zero) &&
        etl::ranges::all_of(record.reserved_after_image_id, is_zero) &&
        etl::ranges::all_of(record.reserved_after_next_image_id, is_zero) &&
        etl::ranges::all_of(record.reserved_after_shown_images, is_zero);

    const bool flag_is_boolean = record.low_battery_hold <= 1;

    const bool quiet_hours_are_hours =
        record.quiet_start_hour < hours_per_day && record.quiet_end_hour < hours_per_day;

    const bool texts_are_terminated = record.current_image_id.back() == '\0' &&
                                      record.next_image_id.back() == '\0' &&
                                      record.time_zone_rule.back() == '\0';

    const bool ids_are_ids = holds_only(record.current_image_id, is_image_id_character) &&
                             holds_only(record.next_image_id, is_image_id_character);

    const bool rule_is_a_rule = holds_only(record.time_zone_rule, is_time_zone_rule_character);

    return reserved_are_zero && flag_is_boolean && quiet_hours_are_hours && texts_are_terminated &&
           ids_are_ids && rule_is_a_rule;
}

} // namespace

EncodedState encode_state(const FrameState& state)
{
    EncodedState encoded = write_record(to_record(state));

    // The checksum excludes its own field, so it is computed first and then stored there.
    etl::byte_stream_writer writer(
        encoded.data() + checksum_offset,
        sizeof(StoredState::checksum),
        etl::endian::little);
    writer.write_unchecked(checksum_of(encoded));

    return encoded;
}

etl::expected<FrameState, StateDecodeError> decode_state(const EncodedState& encoded)
{
    const StoredState record = read_record(encoded);

    if (record.magic != state_magic)
    {
        return etl::unexpected<StateDecodeError>(StateDecodeError::BadMagic);
    }

    if (record.version != state_version)
    {
        return etl::unexpected<StateDecodeError>(StateDecodeError::UnsupportedVersion);
    }

    if (record.checksum != checksum_of(encoded))
    {
        return etl::unexpected<StateDecodeError>(StateDecodeError::ChecksumMismatch);
    }

    if (!has_valid_fields(record))
    {
        return etl::unexpected<StateDecodeError>(StateDecodeError::InvalidField);
    }

    return from_record(record);
}

} // namespace memento
