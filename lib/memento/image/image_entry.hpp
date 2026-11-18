#pragma once

#include "memento_types.hpp"

#include <etl/string.h>
#include <etl/string_view.h>

#include <cstddef>
#include <cstdint>

namespace memento
{

inline constexpr std::size_t max_image_path_length = 95;

using ImagePath = etl::string<max_image_path_length>;

// File paths are derived from the id, so an entry only stores what cannot be derived.
struct ImageEntry
{
    ImageId id;
    std::uint32_t size_bytes = 0;
    std::uint32_t uploaded_at = 0;
};

// Ids end up in file paths: 1-32 characters from [A-Za-z0-9_-] only.
[[nodiscard]] bool is_valid_image_id(etl::string_view id);

[[nodiscard]] ImagePath raw_image_path(etl::string_view id);
[[nodiscard]] ImagePath display_image_path(etl::string_view id);
[[nodiscard]] ImagePath thumb_image_path(etl::string_view id);

} // namespace memento
