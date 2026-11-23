#include "display_bmp.hpp"

#include <unity.h>

namespace
{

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

auto palette_row()
{
    etl::array<std::uint8_t, memento::bmp_row_size> row{};

    for (std::size_t pixel = 0; pixel < memento::photo_width_px; ++pixel)
    {
        const auto rgb = memento::photo_palette[pixel % memento::photo_palette.size()];
        const auto offset = pixel * memento::bmp_bytes_per_pixel;

        row[offset] = static_cast<std::uint8_t>(rgb);
        row[offset + 1] = static_cast<std::uint8_t>(rgb >> 8);
        row[offset + 2] = static_cast<std::uint8_t>(rgb >> 16);
    }

    return row;
}

} // namespace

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

void test_display_ready_row_accepts_every_palette_color()
{
    const auto row = palette_row();

    TEST_ASSERT_TRUE(memento::is_display_ready_row({row.data(), row.size()}));
}

void test_display_ready_row_rejects_wrong_size_and_off_palette_pixels()
{
    auto row = palette_row();

    TEST_ASSERT_FALSE(memento::is_display_ready_row({row.data(), row.size() - 1}));
    TEST_ASSERT_FALSE(memento::is_display_ready_row({row.data(), 0}));

    row[memento::bmp_row_size - 1] ^= 1;
    TEST_ASSERT_FALSE(memento::is_display_ready_row({row.data(), row.size()}));
}

void run_display_bmp_tests()
{
    RUN_TEST(test_bmp_contract_rejects_unsupported_and_truncated_headers);
    RUN_TEST(test_photo_colors_require_exact_preconverted_palette);
    RUN_TEST(test_display_ready_row_accepts_every_palette_color);
    RUN_TEST(test_display_ready_row_rejects_wrong_size_and_off_palette_pixels);
}
