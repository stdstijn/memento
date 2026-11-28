#include "thumbnail.hpp"

#include <etl/array.h>

namespace memento
{

namespace
{

// SOI marker followed by the first byte of the next marker; EOI marker.
constexpr etl::array<std::uint8_t, jpeg_start_marker_size> jpeg_start_marker{0xFF, 0xD8, 0xFF};
constexpr etl::array<std::uint8_t, jpeg_end_marker_size> jpeg_end_marker{0xFF, 0xD9};

constexpr etl::array<std::uint8_t, png_start_marker_size>
    png_start_marker{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
constexpr etl::array<std::uint8_t, png_end_marker_size>
    png_end_marker{'I', 'E', 'N', 'D', 0xAE, 0x42, 0x60, 0x82};

[[nodiscard]] bool bytes_equal(
    etl::span<const std::uint8_t> actual,
    etl::span<const std::uint8_t> expected)
{
    if (actual.size() != expected.size())
    {
        return false;
    }

    for (std::size_t index = 0; index < expected.size(); ++index)
    {
        if (actual[index] != expected[index])
        {
            return false;
        }
    }

    return true;
}

// A file of at most `max_size` bytes that starts with `start_marker` and ends with `end_marker`.
[[nodiscard]] bool has_markers_within_size(
    etl::span<const std::uint8_t> first_bytes,
    etl::span<const std::uint8_t> last_bytes,
    std::uint64_t file_size,
    etl::span<const std::uint8_t> start_marker,
    etl::span<const std::uint8_t> end_marker,
    std::uint64_t max_size)
{
    if (file_size < start_marker.size() + end_marker.size() || file_size > max_size)
    {
        return false;
    }

    return bytes_equal(first_bytes, start_marker) && bytes_equal(last_bytes, end_marker);
}

} // namespace

bool is_valid_thumbnail(
    etl::span<const std::uint8_t> first_bytes,
    etl::span<const std::uint8_t> last_bytes,
    std::uint64_t file_size)
{
    return has_markers_within_size(
        first_bytes,
        last_bytes,
        file_size,
        {jpeg_start_marker.data(), jpeg_start_marker.size()},
        {jpeg_end_marker.data(), jpeg_end_marker.size()},
        max_thumbnail_size);
}

bool is_valid_preview(
    etl::span<const std::uint8_t> first_bytes,
    etl::span<const std::uint8_t> last_bytes,
    std::uint64_t file_size)
{
    return has_markers_within_size(
        first_bytes,
        last_bytes,
        file_size,
        {png_start_marker.data(), png_start_marker.size()},
        {png_end_marker.data(), png_end_marker.size()},
        max_preview_size);
}

} // namespace memento
