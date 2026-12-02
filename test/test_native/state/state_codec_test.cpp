#include "state_codec.hpp"

#include <etl/crc32.h>
#include <unity.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

void test_state_codec_round_trips_and_uses_documented_layout();
void test_state_codec_preserves_all_shown_image_bits();
void test_state_codec_round_trips_empty_and_maximum_length_ids();
void test_state_codec_rejects_invalid_records();
void test_state_codec_accepts_nonzero_padding_before_final_nul();
void test_crc32_matches_standard_check_value();

namespace
{

std::uint32_t calculate_standard_crc32(const std::uint8_t* bytes, std::size_t size)
{
    std::uint32_t crc = 0xFFFFFFFFU;

    for (std::size_t index = 0; index < size; ++index)
    {
        crc ^= bytes[index];

        for (unsigned bit = 0; bit < 8; ++bit)
        {
            if ((crc & 1U) != 0)
            {
                crc = (crc >> 1U) ^ 0xEDB88320U;
            }
            else
            {
                crc >>= 1U;
            }
        }
    }

    return crc ^ 0xFFFFFFFFU;
}

std::uint32_t get_stored_checksum(const memento::EncodedState& encoded)
{
    constexpr std::size_t checksum_offset = memento::encoded_state_size - sizeof(std::uint32_t);

    return static_cast<std::uint32_t>(encoded[checksum_offset]) |
           (static_cast<std::uint32_t>(encoded[checksum_offset + 1]) << 8U) |
           (static_cast<std::uint32_t>(encoded[checksum_offset + 2]) << 16U) |
           (static_cast<std::uint32_t>(encoded[checksum_offset + 3]) << 24U);
}

void rewrite_checksum(memento::EncodedState& encoded)
{
    constexpr std::size_t checksum_offset = memento::encoded_state_size - sizeof(std::uint32_t);
    const std::uint32_t checksum = calculate_standard_crc32(encoded.data(), checksum_offset);

    encoded[checksum_offset] = static_cast<std::uint8_t>(checksum);
    encoded[checksum_offset + 1] = static_cast<std::uint8_t>(checksum >> 8U);
    encoded[checksum_offset + 2] = static_cast<std::uint8_t>(checksum >> 16U);
    encoded[checksum_offset + 3] = static_cast<std::uint8_t>(checksum >> 24U);
}

bool has_decode_error(const memento::EncodedState& encoded, const char* expected_error)
{
    const auto decoded = memento::decode_state(encoded);
    return !decoded && std::strcmp(decoded.error().c_str(), expected_error) == 0;
}

memento::EncodedState make_valid_record()
{
    memento::FrameState state;
    state.current_image_id = "image001";
    return memento::encode_state(state);
}

} // namespace

void test_state_codec_round_trips_and_uses_documented_layout()
{
    memento::FrameState original;
    original.current_image_id = "holiday001";
    original.next_image_id = "garden002";
    original.interval_seconds = 12345;
    original.sequence_number = 0x12345678U;
    original.collection_fingerprint = 0x89ABCDEFU;
    original.low_battery_hold = true;
    original.quiet_start_hour = 22;
    original.quiet_end_hour = 7;
    original.time_zone_rule = "STD-1DST,M3.5.0,M10.5.0/3";
    original.shown_images.set(0);
    original.shown_images.set(7);

    const memento::EncodedState encoded = memento::encode_state(original);

    TEST_ASSERT_EQUAL_UINT32(244, encoded.size());

    TEST_ASSERT_EQUAL_UINT8(0x4F, encoded[0]);
    TEST_ASSERT_EQUAL_UINT8(0x4D, encoded[1]);
    TEST_ASSERT_EQUAL_UINT8(0x45, encoded[2]);
    TEST_ASSERT_EQUAL_UINT8(0x4D, encoded[3]);

    TEST_ASSERT_EQUAL_UINT8(8, encoded[4]);
    TEST_ASSERT_EQUAL_UINT8(0, encoded[5]);

    TEST_ASSERT_EQUAL_UINT8(0x78, encoded[8]);
    TEST_ASSERT_EQUAL_UINT8(0x56, encoded[9]);
    TEST_ASSERT_EQUAL_UINT8(0x34, encoded[10]);
    TEST_ASSERT_EQUAL_UINT8(0x12, encoded[11]);

    TEST_ASSERT_EQUAL_UINT8(0x39, encoded[12]);
    TEST_ASSERT_EQUAL_UINT8(0x30, encoded[13]);

    TEST_ASSERT_EQUAL_UINT8(1, encoded[16]);
    TEST_ASSERT_EQUAL_UINT8(22, encoded[17]);
    TEST_ASSERT_EQUAL_UINT8(7, encoded[18]);
    TEST_ASSERT_EQUAL_UINT8('h', encoded[20]);
    TEST_ASSERT_EQUAL_UINT8('g', encoded[40]);
    TEST_ASSERT_EQUAL_UINT8(0, encoded[49]);
    TEST_ASSERT_EQUAL_UINT8(0x81, encoded[60]);

    TEST_ASSERT_EQUAL_UINT8('S', encoded[188]);
    TEST_ASSERT_EQUAL_UINT8(0, encoded[213]);

    TEST_ASSERT_EQUAL_UINT8(0xEF, encoded[236]);
    TEST_ASSERT_EQUAL_UINT8(0xCD, encoded[237]);
    TEST_ASSERT_EQUAL_UINT8(0xAB, encoded[238]);
    TEST_ASSERT_EQUAL_UINT8(0x89, encoded[239]);

    TEST_ASSERT_EQUAL_UINT32(
        calculate_standard_crc32(encoded.data(), 240),
        get_stored_checksum(encoded));

    const auto decoded = memento::decode_state(encoded);
    TEST_ASSERT_TRUE(decoded.has_value());

    TEST_ASSERT_EQUAL_STRING(original.current_image_id.c_str(), decoded->current_image_id.c_str());
    TEST_ASSERT_EQUAL_STRING(original.next_image_id.c_str(), decoded->next_image_id.c_str());
    TEST_ASSERT_EQUAL_UINT32(original.interval_seconds, decoded->interval_seconds);
    TEST_ASSERT_EQUAL_UINT32(original.sequence_number, decoded->sequence_number);
    TEST_ASSERT_EQUAL_UINT32(original.collection_fingerprint, decoded->collection_fingerprint);
    TEST_ASSERT_EQUAL(original.low_battery_hold, decoded->low_battery_hold);
    TEST_ASSERT_EQUAL_UINT8(original.quiet_start_hour, decoded->quiet_start_hour);
    TEST_ASSERT_EQUAL_UINT8(original.quiet_end_hour, decoded->quiet_end_hour);
    TEST_ASSERT_EQUAL_STRING(original.time_zone_rule.c_str(), decoded->time_zone_rule.c_str());
    TEST_ASSERT_TRUE(original.shown_images == decoded->shown_images);
}

void test_state_codec_preserves_all_shown_image_bits()
{
    memento::FrameState original;
    constexpr std::size_t test_indices[]{0, 7, 8, 63, 64, 127, 128, 511, 512, 999};

    for (const std::size_t index : test_indices)
    {
        original.shown_images.set(index);
    }

    const auto decoded = memento::decode_state(memento::encode_state(original));
    TEST_ASSERT_TRUE(decoded.has_value());

    for (std::size_t index = 0; index < memento::max_images; ++index)
    {
        bool expected = false;

        for (const std::size_t test_index : test_indices)
        {
            if (index == test_index)
            {
                expected = true;
            }
        }

        TEST_ASSERT_EQUAL(expected, decoded->shown_images.test(index));
    }
}

void test_state_codec_round_trips_empty_and_maximum_length_ids()
{
    memento::FrameState empty_state;
    const auto decoded_empty = memento::decode_state(memento::encode_state(empty_state));

    TEST_ASSERT_TRUE(decoded_empty.has_value());
    TEST_ASSERT_TRUE(decoded_empty->current_image_id.empty());
    TEST_ASSERT_TRUE(decoded_empty->next_image_id.empty());
    TEST_ASSERT_TRUE(decoded_empty->time_zone_rule.empty());

    memento::FrameState maximum_id_state;

    for (std::size_t index = 0; index < memento::max_image_id_length; ++index)
    {
        maximum_id_state.current_image_id.push_back('x');
        maximum_id_state.next_image_id.push_back('y');
    }
    for (std::size_t index = 0; index < memento::max_time_zone_rule_length; ++index)
    {
        maximum_id_state.time_zone_rule.push_back('z');
    }

    const auto decoded_maximum = memento::decode_state(memento::encode_state(maximum_id_state));

    TEST_ASSERT_TRUE(decoded_maximum.has_value());
    TEST_ASSERT_EQUAL_UINT32(
        memento::max_image_id_length,
        decoded_maximum->current_image_id.size());

    TEST_ASSERT_EQUAL_STRING(
        maximum_id_state.current_image_id.c_str(),
        decoded_maximum->current_image_id.c_str());
    TEST_ASSERT_EQUAL_STRING(
        maximum_id_state.next_image_id.c_str(),
        decoded_maximum->next_image_id.c_str());
    TEST_ASSERT_EQUAL_STRING(
        maximum_id_state.time_zone_rule.c_str(),
        decoded_maximum->time_zone_rule.c_str());
}

void test_state_codec_rejects_invalid_records()
{
    const memento::EncodedState valid = make_valid_record();

    auto bad_magic = valid;
    bad_magic[0] ^= 0x01;
    rewrite_checksum(bad_magic);
    TEST_ASSERT_TRUE(has_decode_error(bad_magic, "BadMagic"));

    auto old_version = valid;
    old_version[4] = 2;
    rewrite_checksum(old_version);
    TEST_ASSERT_TRUE(has_decode_error(old_version, "UnsupportedVersion"));

    // A version 7 record (before the quiet hours) resets to defaults like any older one.
    auto previous_version = valid;
    previous_version[4] = 7;
    rewrite_checksum(previous_version);
    TEST_ASSERT_TRUE(has_decode_error(previous_version, "UnsupportedVersion"));

    auto bad_checksum = valid;
    bad_checksum[20] ^= 0x01;
    TEST_ASSERT_TRUE(has_decode_error(bad_checksum, "ChecksumMismatch"));

    auto invalid_flag = valid;
    invalid_flag[16] = 2;
    rewrite_checksum(invalid_flag);
    TEST_ASSERT_TRUE(has_decode_error(invalid_flag, "InvalidField"));

    auto invalid_reserved_after_version = valid;
    invalid_reserved_after_version[6] = 1;
    rewrite_checksum(invalid_reserved_after_version);
    TEST_ASSERT_TRUE(has_decode_error(invalid_reserved_after_version, "InvalidField"));

    auto invalid_quiet_start = valid;
    invalid_quiet_start[17] = 24;
    rewrite_checksum(invalid_quiet_start);
    TEST_ASSERT_TRUE(has_decode_error(invalid_quiet_start, "InvalidField"));

    auto invalid_quiet_end = valid;
    invalid_quiet_end[18] = 24;
    rewrite_checksum(invalid_quiet_end);
    TEST_ASSERT_TRUE(has_decode_error(invalid_quiet_end, "InvalidField"));

    auto invalid_reserved_after_quiet_hours = valid;
    invalid_reserved_after_quiet_hours[19] = 1;
    rewrite_checksum(invalid_reserved_after_quiet_hours);
    TEST_ASSERT_TRUE(has_decode_error(invalid_reserved_after_quiet_hours, "InvalidField"));

    auto invalid_reserved_after_image_id = valid;
    invalid_reserved_after_image_id[37] = 1;
    rewrite_checksum(invalid_reserved_after_image_id);
    TEST_ASSERT_TRUE(has_decode_error(invalid_reserved_after_image_id, "InvalidField"));

    auto invalid_reserved_after_next_image_id = valid;
    invalid_reserved_after_next_image_id[57] = 1;
    rewrite_checksum(invalid_reserved_after_next_image_id);
    TEST_ASSERT_TRUE(has_decode_error(invalid_reserved_after_next_image_id, "InvalidField"));

    auto invalid_reserved_after_shown_images = valid;
    invalid_reserved_after_shown_images[185] = 1;
    rewrite_checksum(invalid_reserved_after_shown_images);
    TEST_ASSERT_TRUE(has_decode_error(invalid_reserved_after_shown_images, "InvalidField"));

    auto invalid_final_byte = valid;
    invalid_final_byte[36] = 'x';
    rewrite_checksum(invalid_final_byte);
    TEST_ASSERT_TRUE(has_decode_error(invalid_final_byte, "InvalidField"));

    auto unterminated_image_id = valid;
    for (std::size_t index = 20; index < 37; ++index)
    {
        unterminated_image_id[index] = 'x';
    }
    rewrite_checksum(unterminated_image_id);
    TEST_ASSERT_TRUE(has_decode_error(unterminated_image_id, "InvalidField"));

    auto unterminated_next_image_id = valid;
    for (std::size_t index = 40; index < 57; ++index)
    {
        unterminated_next_image_id[index] = 'x';
    }
    rewrite_checksum(unterminated_next_image_id);
    TEST_ASSERT_TRUE(has_decode_error(unterminated_next_image_id, "InvalidField"));

    auto uppercase_image_id = valid;
    uppercase_image_id[20] = 'I';
    rewrite_checksum(uppercase_image_id);
    TEST_ASSERT_TRUE(has_decode_error(uppercase_image_id, "InvalidField"));

    auto path_in_next_image_id = valid;
    path_in_next_image_id[40] = '.';
    path_in_next_image_id[41] = '.';
    path_in_next_image_id[42] = '/';
    rewrite_checksum(path_in_next_image_id);
    TEST_ASSERT_TRUE(has_decode_error(path_in_next_image_id, "InvalidField"));

    auto unterminated_time_zone_rule = valid;
    unterminated_time_zone_rule[235] = 'x';
    rewrite_checksum(unterminated_time_zone_rule);
    TEST_ASSERT_TRUE(has_decode_error(unterminated_time_zone_rule, "InvalidField"));

    auto quote_in_time_zone_rule = valid;
    quote_in_time_zone_rule[188] = '"';
    rewrite_checksum(quote_in_time_zone_rule);
    TEST_ASSERT_TRUE(has_decode_error(quote_in_time_zone_rule, "InvalidField"));

    auto space_in_time_zone_rule = valid;
    space_in_time_zone_rule[188] = ' ';
    rewrite_checksum(space_in_time_zone_rule);
    TEST_ASSERT_TRUE(has_decode_error(space_in_time_zone_rule, "InvalidField"));
}

void test_state_codec_accepts_nonzero_padding_before_final_nul()
{
    auto encoded = make_valid_record();
    encoded[30] = 'x';
    rewrite_checksum(encoded);

    const auto decoded = memento::decode_state(encoded);
    TEST_ASSERT_TRUE(decoded.has_value());
    TEST_ASSERT_FALSE(decoded->low_battery_hold);
    TEST_ASSERT_EQUAL_STRING("image001", decoded->current_image_id.c_str());
}

void test_crc32_matches_standard_check_value()
{
    constexpr char input[] = "123456789";
    const etl::crc32 checksum(input, input + sizeof(input) - 1);

    TEST_ASSERT_EQUAL_HEX32(0xCBF43926U, checksum.value());
}

void run_state_codec_tests()
{
    RUN_TEST(test_state_codec_round_trips_and_uses_documented_layout);
    RUN_TEST(test_state_codec_preserves_all_shown_image_bits);
    RUN_TEST(test_state_codec_round_trips_empty_and_maximum_length_ids);
    RUN_TEST(test_state_codec_rejects_invalid_records);
    RUN_TEST(test_state_codec_accepts_nonzero_padding_before_final_nul);
    RUN_TEST(test_crc32_matches_standard_check_value);
}
