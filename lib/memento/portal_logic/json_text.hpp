#pragma once

#include <etl/string.h>
#include <etl/string_view.h>

#include <cstddef>

namespace memento
{

// A control byte becomes \u00XX, the longest escape; the string also gets two quotes. So a text
// of n bytes needs at most n * json_longest_escape_length + json_quotes_length characters.
inline constexpr std::size_t json_longest_escape_length = 6;
inline constexpr std::size_t json_quotes_length = 2;

// Appends `text` to `out` as a quoted JSON string. Quotes, backslashes and control bytes are
// escaped; other bytes, such as UTF-8 in a network name, are copied as they are. Returns false
// and leaves `out` unchanged when the result does not fit.
[[nodiscard]] bool append_json_string(etl::istring& out, etl::string_view text);

} // namespace memento
