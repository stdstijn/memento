#pragma once

#include <etl/array.h>
#include <etl/optional.h>
#include <etl/span.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

inline constexpr std::size_t photo_width_px = 600;
inline constexpr std::size_t photo_height_px = 448;

inline constexpr std::size_t bmp_header_size = 54;
inline constexpr std::size_t bmp_bytes_per_pixel = 3;
inline constexpr std::size_t bmp_row_size = photo_width_px * bmp_bytes_per_pixel;

inline constexpr std::size_t display_bmp_size = bmp_header_size + bmp_row_size * photo_height_px;

static_assert(bmp_row_size % 4 == 0, "Display BMP rows must not need alignment padding");

inline constexpr etl::array<std::uint32_t, 7> photo_palette{
    0x000000,
    0xFFFFFF,
    0x00FF00,
    0x0000FF,
    0xFF0000,
    0xFFFF00,
    0xFF8000,
};

[[nodiscard]] bool is_valid_display_bmp_header(
    etl::span<const std::uint8_t> header,
    std::uint64_t file_size);

[[nodiscard]] etl::optional<std::uint8_t> photo_color_index(
    std::uint8_t red,
    std::uint8_t green,
    std::uint8_t blue);

[[nodiscard]] bool is_display_ready_row(etl::span<const std::uint8_t> row);

} // namespace memento
