#include "collection_state.hpp"
#include "display_bmp.hpp"
#include "manifest_parser.hpp"

#include <unity.h>

#include <string>

namespace
{

etl::expected<void, memento::ManifestError> parse(
    memento::ImageManifest& manifest,
    const std::string& text)
{
    memento::ManifestParser parser(manifest);
    for (const char byte : text)
    {
        const auto result = parser.append(byte);
        if (!result)
        {
            return result;
        }
    }
    return parser.finish();
}

void put_u32(
    etl::array<std::uint8_t, memento::bmp_header_size>& header,
    std::size_t offset,
    std::uint32_t value)
{
    for (std::size_t index = 0; index < sizeof(value); ++index)
    {
        header[offset + index] = static_cast<std::uint8_t>(value >> (index * 8));
    }
}

auto valid_bmp_header()
{
    etl::array<std::uint8_t, memento::bmp_header_size> header{};
    header[0] = 'B';
    header[1] = 'M';
    put_u32(header, 2, memento::display_bmp_size);
    put_u32(header, 10, memento::bmp_header_size);
    put_u32(header, 14, 40);
    put_u32(header, 18, memento::photo_width_px);
    put_u32(header, 22, memento::photo_height_px);
    header[26] = 1;
    header[28] = 24;
    put_u32(header, 34, memento::bmp_row_size * memento::photo_height_px);
    return header;
}

bool valid_header(const etl::array<std::uint8_t, memento::bmp_header_size>& header)
{
    return memento::is_valid_display_bmp_header(
        {header.data(), header.size()},
        memento::display_bmp_size);
}

} // namespace

void test_manifest_parser_validates_header_ids_and_termination()
{
    memento::ImageManifest manifest;
    TEST_ASSERT_TRUE(parse(manifest, "MEMENTO_MANIFEST_V1\nfirst\nsecond\n").has_value());
    TEST_ASSERT_EQUAL_UINT32(2, manifest.count());
    TEST_ASSERT_EQUAL_STRING("first", manifest.list()[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("second", manifest.list()[1].id.c_str());
    TEST_ASSERT_TRUE(parse(manifest, "MEMENTO_MANIFEST_V1\n").has_value());
    TEST_ASSERT_EQUAL_UINT32(0, manifest.count());

    const std::string invalid[]{"",
        "MEMENTO_MANIFEST_V2\n",
        "MEMENTO_MANIFEST_V1",
        "MEMENTO_MANIFEST_V1\nfirst",
        "MEMENTO_MANIFEST_V1\n\n",
        "MEMENTO_MANIFEST_V1\nfirst\nfirst\n",
        "MEMENTO_MANIFEST_V1\n../unsafe\n",
        "MEMENTO_MANIFEST_V1\nwhite space\n",
        "MEMENTO_MANIFEST_V1\r\nfirst\r\n",
        "MEMENTO_MANIFEST_V1\n" + std::string("ab\0cd", 5) + "\n",
        "MEMENTO_MANIFEST_V1\n" + std::string(memento::max_image_id_length + 1, 'x') + "\n"};
    for (const auto& text : invalid)
    {
        TEST_ASSERT_FALSE(parse(manifest, text).has_value());
    }
}

void test_manifest_parser_capacity_and_fingerprint_order()
{
    memento::ImageManifest manifest;
    std::string text = "MEMENTO_MANIFEST_V1\n";
    for (std::size_t index = 0; index < memento::max_images; ++index)
    {
        text += "image_" + std::to_string(index) + "\n";
    }
    TEST_ASSERT_TRUE(parse(manifest, text).has_value());
    TEST_ASSERT_EQUAL_UINT32(memento::max_images, manifest.count());
    TEST_ASSERT_FALSE(parse(manifest, text + "overflow\n").has_value());

    TEST_ASSERT_TRUE(parse(manifest, "MEMENTO_MANIFEST_V1\nfirst\nsecond\n").has_value());
    const auto original = manifest.fingerprint();
    TEST_ASSERT_TRUE(parse(manifest, "MEMENTO_MANIFEST_V1\nfirst\nsecond\n").has_value());
    TEST_ASSERT_EQUAL_HEX32(original, manifest.fingerprint());
    TEST_ASSERT_TRUE(parse(manifest, "MEMENTO_MANIFEST_V1\nsecond\nfirst\n").has_value());
    TEST_ASSERT_NOT_EQUAL(original, manifest.fingerprint());
    TEST_ASSERT_TRUE(parse(manifest, "MEMENTO_MANIFEST_V1\nfirst\n").has_value());
    TEST_ASSERT_NOT_EQUAL(original, manifest.fingerprint());
    TEST_ASSERT_TRUE(parse(
        manifest,
        "MEMENTO_MANIFEST_V1\n" + std::string(memento::max_image_id_length, 'x') + "\n")
            .has_value());
}

void test_manifest_errors_expose_etl_names()
{
    memento::ImageManifest manifest;
    const auto version = parse(manifest, "MEMENTO_MANIFEST_V2\n");
    TEST_ASSERT_FALSE(version.has_value());
    TEST_ASSERT_EQUAL_STRING("UnsupportedVersion", version.error().c_str());

    const auto invalid = parse(manifest, "MEMENTO_MANIFEST_V1\n../unsafe\n");
    TEST_ASSERT_FALSE(invalid.has_value());
    TEST_ASSERT_EQUAL_STRING("InvalidId", invalid.error().c_str());

    const auto duplicate = parse(manifest, "MEMENTO_MANIFEST_V1\nfirst\nfirst\n");
    TEST_ASSERT_FALSE(duplicate.has_value());
    TEST_ASSERT_EQUAL_STRING("DuplicateId", duplicate.error().c_str());

    const auto truncated = parse(manifest, "MEMENTO_MANIFEST_V1\nfirst");
    TEST_ASSERT_FALSE(truncated.has_value());
    TEST_ASSERT_EQUAL_STRING("Truncated", truncated.error().c_str());

    std::string text = "MEMENTO_MANIFEST_V1\n";
    for (std::size_t index = 0; index <= memento::max_images; ++index)
    {
        text += "image_" + std::to_string(index) + "\n";
    }
    const auto full = parse(manifest, text);
    TEST_ASSERT_FALSE(full.has_value());
    TEST_ASSERT_EQUAL_STRING("Full", full.error().c_str());
}

void test_collection_change_resets_only_collection_progress()
{
    memento::ImageManifest manifest;
    TEST_ASSERT_TRUE(parse(manifest, "MEMENTO_MANIFEST_V1\nfirst\nsecond\n").has_value());
    memento::FrameState state;
    state.interval_seconds = 60;
    state.sequence_number = 5;
    state.current_image_id = "second";
    state.shown_images.set(1);
    TEST_ASSERT_TRUE(memento::reconcile_collection(state, manifest));
    TEST_ASSERT_TRUE(state.shown_images.none());
    TEST_ASSERT_EQUAL_STRING("second", state.current_image_id.c_str());
    TEST_ASSERT_EQUAL_UINT32(60, state.interval_seconds);
    TEST_ASSERT_EQUAL_UINT32(5, state.sequence_number);
    state.shown_images.set(1);
    TEST_ASSERT_FALSE(memento::reconcile_collection(state, manifest));
    TEST_ASSERT_TRUE(state.shown_images.test(1));
    TEST_ASSERT_TRUE(parse(manifest, "MEMENTO_MANIFEST_V1\nfirst\n").has_value());
    TEST_ASSERT_TRUE(memento::reconcile_collection(state, manifest));
    TEST_ASSERT_TRUE(state.current_image_id.empty());
    TEST_ASSERT_TRUE(state.shown_images.none());
}

void test_bmp_contract_rejects_unsupported_and_truncated_headers()
{
    auto header = valid_bmp_header();
    TEST_ASSERT_TRUE(valid_header(header));
    TEST_ASSERT_FALSE(
        memento::is_valid_display_bmp_header(
            {header.data(), header.size() - 1},
            memento::display_bmp_size));
    TEST_ASSERT_FALSE(
        memento::is_valid_display_bmp_header(
            {header.data(), header.size()},
            memento::display_bmp_size - 1));
    TEST_ASSERT_FALSE(
        memento::is_valid_display_bmp_header(
            {header.data(), header.size()},
            memento::display_bmp_size + 1));
    const std::size_t invalid_offsets[]{0, 2, 6, 10, 14, 18, 22, 26, 28, 30, 34, 46, 50};
    for (const auto offset : invalid_offsets)
    {
        auto invalid = header;
        invalid[offset] ^= 1;
        TEST_ASSERT_FALSE(valid_header(invalid));
    }
    put_u32(header, 22, 0xFFFFFE40U);
    TEST_ASSERT_FALSE(valid_header(header));
    header = valid_bmp_header();
    put_u32(header, 34, 0);
    TEST_ASSERT_TRUE(valid_header(header));
}

void test_photo_colors_require_exact_preconverted_palette()
{
    for (std::size_t index = 0; index < memento::photo_palette.size(); ++index)
    {
        const auto rgb = memento::photo_palette[index];
        const auto color = memento::photo_color_index(
            static_cast<std::uint8_t>(rgb >> 16),
            static_cast<std::uint8_t>(rgb >> 8),
            static_cast<std::uint8_t>(rgb));
        TEST_ASSERT_TRUE(color.has_value());
        TEST_ASSERT_EQUAL_UINT8(index, *color);
    }
    TEST_ASSERT_FALSE(memento::photo_color_index(255, 165, 0).has_value());
    TEST_ASSERT_FALSE(memento::photo_color_index(128, 128, 128).has_value());
}

void run_photo_cycle_tests()
{
    RUN_TEST(test_manifest_parser_validates_header_ids_and_termination);
    RUN_TEST(test_manifest_parser_capacity_and_fingerprint_order);
    RUN_TEST(test_manifest_errors_expose_etl_names);
    RUN_TEST(test_collection_change_resets_only_collection_progress);
    RUN_TEST(test_bmp_contract_rejects_unsupported_and_truncated_headers);
    RUN_TEST(test_photo_colors_require_exact_preconverted_palette);
}
