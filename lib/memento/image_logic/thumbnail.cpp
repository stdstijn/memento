#include "thumbnail.hpp"

#include <etl/array.h>

namespace memento
{

namespace
{

// SOI marker followed by the first byte of the next marker; EOI marker.
constexpr etl::array<std::uint8_t, jpeg_start_marker_size> jpeg_start_marker{0xFF, 0xD8, 0xFF};
constexpr etl::array<std::uint8_t, jpeg_end_marker_size> jpeg_end_marker{0xFF, 0xD9};

constexpr std::uint64_t min_thumbnail_size = jpeg_start_marker_size + jpeg_end_marker_size;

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

} // namespace

bool is_valid_thumbnail(
    etl::span<const std::uint8_t> first_bytes,
    etl::span<const std::uint8_t> last_bytes,
    std::uint64_t file_size)
{
    if (file_size < min_thumbnail_size || file_size > max_thumbnail_size)
    {
        return false;
    }

    return bytes_equal(first_bytes, {jpeg_start_marker.data(), jpeg_start_marker.size()}) &&
           bytes_equal(last_bytes, {jpeg_end_marker.data(), jpeg_end_marker.size()});
}

} // namespace memento
