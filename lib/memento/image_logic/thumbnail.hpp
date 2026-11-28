#pragma once

#include <etl/span.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

inline constexpr std::uint64_t max_thumbnail_size = 32 * 1024;

inline constexpr std::size_t jpeg_start_marker_size = 3;
inline constexpr std::size_t jpeg_end_marker_size = 2;

// A thumbnail is a small JPEG made by the browser. The device only checks that it is a plausible
// JPEG of bounded size: `first_bytes` and `last_bytes` hold the start and the end of the file.
[[nodiscard]] bool is_valid_thumbnail(
    etl::span<const std::uint8_t> first_bytes,
    etl::span<const std::uint8_t> last_bytes,
    std::uint64_t file_size);

} // namespace memento
