#pragma once

#include <etl/string.h>
#include <etl/string_view.h>

#include <cstddef>

namespace memento
{

// A caption is one short line of UTF-8 text; its byte limit bounds the file and the buffers.
inline constexpr std::size_t max_caption_bytes = 100;

using CaptionText = etl::string<max_caption_bytes>;

// Whether the text may be stored as a photo's caption: 1 to max_caption_bytes bytes of valid
// UTF-8 (no overlong forms, surrogates or code points past U+10FFFF), no control characters
// (C0, DEL, C1, and the Unicode line and paragraph separators, so it stays one line) and no space
// at either end. Empty text is not a caption; the portal treats it as "remove".
[[nodiscard]] bool is_valid_caption(etl::string_view text);

} // namespace memento
