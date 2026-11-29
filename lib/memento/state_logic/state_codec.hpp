#pragma once

#include "memento_types.hpp"

#include <etl/array.h>
#include <etl/enum_type.h>
#include <etl/expected.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

/**
 * On-disk state record (mirrored field by field by StoredState in state_codec.cpp).
 * Multi-byte integers are little-endian; CRC-32/ISO-HDLC
 * (poly 0x04C11DB7, init/xorout 0xFFFFFFFF, reflected input/output) covers bytes [0, 240).
 *
 * Offset  Size  Field                   Encoding
 *      0     4  magic                   u32 0x4D454D4F, stored as bytes 4F 4D 45 4D
 *      4     2  version                 u16, currently 8
 *      6     2  reserved                zero
 *      8     4  sequence_number         u32
 *     12     4  interval_seconds        u32
 *     16     1  low_battery_hold        u8, 0 or 1
 *     17     1  quiet_start_hour        u8, 0 to 23
 *     18     1  quiet_end_hour          u8, 0 to 23; equal to the start for no quiet hours
 *     19     1  reserved                zero
 *     20    17  current_image_id        ASCII, NUL terminated and zero padded
 *     37     3  reserved                zero
 *     40    17  next_image_id           ASCII, NUL terminated and zero padded; empty for none
 *     57     3  reserved                zero
 *     60   125  shown_images            bit i is byte i/8, bit i%8 (least-significant bit first)
 *    185     3  reserved                zero
 *    188    48  time_zone_rule          ASCII POSIX TZ rule, NUL terminated and zero padded
 *    236     4  collection_fingerprint  CRC-32 of byte 1, then each ID and a NUL
 *    240     4  checksum                CRC-32 of bytes [0, 240), little-endian
 *    244       End of record
 *
 * Decoder requires zero reserved fields, a 0/1 flag, quiet hours below 24, a NUL in the final
 * byte of each ID and of the rule, and only [a-z0-9] before an ID's first NUL.
 * Nonzero bytes after an earlier NUL are ignored. Older state versions reset to defaults.
 */

inline constexpr std::uint32_t state_magic = 0x4D454D4F; // "MEMO"
inline constexpr std::uint16_t state_version = 8;

inline constexpr std::size_t encoded_state_size = 244;

using EncodedState = etl::array<std::uint8_t, encoded_state_size>;

struct StateDecodeError
{
    enum enum_type
    {
        BadMagic,
        UnsupportedVersion,
        ChecksumMismatch,
        InvalidField,
    };

    ETL_DECLARE_ENUM_TYPE(StateDecodeError, std::uint8_t)
    ETL_ENUM_TYPE(BadMagic, "BadMagic")
    ETL_ENUM_TYPE(UnsupportedVersion, "UnsupportedVersion")
    ETL_ENUM_TYPE(ChecksumMismatch, "ChecksumMismatch")
    ETL_ENUM_TYPE(InvalidField, "InvalidField")
    ETL_END_ENUM_TYPE
};

[[nodiscard]] EncodedState encode_state(const FrameState& state);
[[nodiscard]] etl::expected<FrameState, StateDecodeError> decode_state(const EncodedState& encoded);

} // namespace memento
