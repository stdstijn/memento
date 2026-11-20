#include "display_bmp.hpp"

namespace memento
{

namespace
{

// Byte offsets in the BMP file header and BITMAPINFOHEADER.
constexpr std::size_t signature_offset = 0;
constexpr std::size_t file_size_offset = 2;
constexpr std::size_t reserved_fields_offset = 6;
constexpr std::size_t pixel_data_offset = 10;
constexpr std::size_t dib_header_size_offset = 14;
constexpr std::size_t width_offset = 18;
constexpr std::size_t height_offset = 22;
constexpr std::size_t color_planes_offset = 26;
constexpr std::size_t bits_per_pixel_offset = 28;
constexpr std::size_t compression_offset = 30;
constexpr std::size_t pixel_data_size_offset = 34;
constexpr std::size_t color_table_size_offset = 46;
constexpr std::size_t important_colors_offset = 50;

constexpr std::uint32_t bitmap_info_header_size = 40;
constexpr std::uint16_t required_color_planes = 1;
constexpr std::uint16_t rgb_bits_per_pixel = 24;
constexpr std::uint32_t uncompressed = 0;
constexpr std::uint32_t unspecified_pixel_data_size = 0;
constexpr std::uint32_t no_color_table = 0;
constexpr std::uint32_t all_colors_important = 0;
constexpr std::uint32_t expected_pixel_data_size = bmp_row_size * photo_height_px;

std::uint32_t read_u32(etl::span<const std::uint8_t> bytes, std::size_t offset)
{
    return std::uint32_t{bytes[offset]} | (std::uint32_t{bytes[offset + 1]} << 8) |
           (std::uint32_t{bytes[offset + 2]} << 16) | (std::uint32_t{bytes[offset + 3]} << 24);
}

std::uint16_t read_u16(etl::span<const std::uint8_t> bytes, std::size_t offset)
{
    return std::uint16_t{bytes[offset]} | (std::uint16_t{bytes[offset + 1]} << 8);
}
} // namespace

bool is_valid_display_bmp_header(etl::span<const std::uint8_t> header, std::uint64_t file_size)
{
    if (header.size() != bmp_header_size || file_size != display_bmp_size)
    {
        return false;
    }

    const auto pixel_size = read_u32(header, pixel_data_size_offset);
    return header[signature_offset] == 'B' && header[signature_offset + 1] == 'M' &&
           read_u32(header, file_size_offset) == display_bmp_size &&
           read_u32(header, reserved_fields_offset) == 0 &&
           read_u32(header, pixel_data_offset) == bmp_header_size &&
           read_u32(header, dib_header_size_offset) == bitmap_info_header_size &&
           read_u32(header, width_offset) == photo_width_px &&
           read_u32(header, height_offset) == photo_height_px &&
           read_u16(header, color_planes_offset) == required_color_planes &&
           read_u16(header, bits_per_pixel_offset) == rgb_bits_per_pixel &&
           read_u32(header, compression_offset) == uncompressed &&
           (pixel_size == unspecified_pixel_data_size || pixel_size == expected_pixel_data_size) &&
           read_u32(header, color_table_size_offset) == no_color_table &&
           read_u32(header, important_colors_offset) == all_colors_important;
}

etl::optional<std::uint8_t> photo_color_index(
    std::uint8_t red,
    std::uint8_t green,
    std::uint8_t blue)
{
    const auto rgb = (std::uint32_t{red} << 16) | (std::uint32_t{green} << 8) | blue;

    for (std::size_t index = 0; index < photo_palette.size(); ++index)
    {
        if (photo_palette[index] == rgb)
        {
            return static_cast<std::uint8_t>(index);
        }
    }

    return etl::nullopt;
}

bool is_display_ready_row(etl::span<const std::uint8_t> row)
{
    if (row.size() != bmp_row_size)
    {
        return false;
    }

    // BMP pixels are stored blue, green, red.
    for (std::size_t offset = 0; offset < row.size(); offset += bmp_bytes_per_pixel)
    {
        if (!photo_color_index(row[offset + 2], row[offset + 1], row[offset]))
        {
            return false;
        }
    }

    return true;
}

} // namespace memento
