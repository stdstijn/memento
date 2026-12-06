#pragma once

#include <etl/span.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

inline constexpr std::uint64_t max_thumbnail_size = 32 * 1024;
// A panel-sized 4-bit palette PNG fits even when it does not compress at all (134 848 bytes of
// rows plus the zlib and PNG framing), so every preview the page makes is accepted.
inline constexpr std::uint64_t max_preview_size = 136 * 1024;

inline constexpr std::size_t jpeg_start_marker_size = 3;
inline constexpr std::size_t jpeg_end_marker_size = 2;
// The PNG signature; the IEND chunk's type and CRC, which end every PNG.
inline constexpr std::size_t png_start_marker_size = 8;
inline constexpr std::size_t png_end_marker_size = 8;

// A thumbnail is a small JPEG made by the browser. The device only checks that it is a plausible
// JPEG of bounded size: `first_bytes` and `last_bytes` hold the start and the end of the file.
[[nodiscard]] bool is_valid_thumbnail(
    etl::span<const std::uint8_t> first_bytes,
    etl::span<const std::uint8_t> last_bytes,
    std::uint64_t file_size);

// A preview is the dithered photo at full panel size as a PNG made by the browser or the PC tool,
// for the portal's photo sheet. Checked like a thumbnail: the PNG signature at the start, the IEND
// chunk at the end and a bounded size.
[[nodiscard]] bool is_valid_preview(
    etl::span<const std::uint8_t> first_bytes,
    etl::span<const std::uint8_t> last_bytes,
    std::uint64_t file_size);

} // namespace memento
