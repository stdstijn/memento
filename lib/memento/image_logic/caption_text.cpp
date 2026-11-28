#include "caption_text.hpp"

#include <etl/optional.h>

#include <cstdint>

namespace memento
{

namespace
{

constexpr char space = ' ';

constexpr std::uint32_t last_c0_control = 0x1F;
constexpr std::uint32_t delete_control = 0x7F;
constexpr std::uint32_t first_c1_control = 0x80;
constexpr std::uint32_t last_c1_control = 0x9F;
constexpr std::uint32_t line_separator = 0x2028;
constexpr std::uint32_t paragraph_separator = 0x2029;
constexpr std::uint32_t first_surrogate = 0xD800;
constexpr std::uint32_t last_surrogate = 0xDFFF;
constexpr std::uint32_t last_code_point = 0x10FFFF;

constexpr std::uint8_t continuation_mask = 0xC0;
constexpr std::uint8_t continuation_marker = 0x80;
constexpr std::uint8_t continuation_payload = 0x3F;
constexpr unsigned continuation_bits = 6;

// The lead byte of a UTF-8 sequence: its marker bits, the payload bits it carries, how many
// continuation bytes follow and the smallest code point that needs this length (smaller ones
// would be overlong).
struct LeadByte
{
    std::uint8_t mask;
    std::uint8_t marker;
    std::size_t continuation_count;
    std::uint32_t smallest_code_point;
};

constexpr LeadByte lead_bytes[]{
    {0x80, 0x00, 0, 0x0000},
    {0xE0, 0xC0, 1, 0x0080},
    {0xF0, 0xE0, 2, 0x0800},
    {0xF8, 0xF0, 3, 0x10000},
};

// Decodes the code point starting at `position` and advances past it; nullopt for invalid UTF-8.
[[nodiscard]] etl::optional<std::uint32_t> decode_code_point(
    etl::string_view text,
    std::size_t& position)
{
    const auto first = static_cast<std::uint8_t>(text[position]);

    for (const LeadByte& lead : lead_bytes)
    {
        if ((first & lead.mask) != lead.marker)
        {
            continue;
        }
        // The continuation bytes must all be inside the text.
        if (position + lead.continuation_count >= text.size())
        {
            return etl::nullopt;
        }

        std::uint32_t code_point = first & static_cast<std::uint8_t>(~lead.mask);
        for (std::size_t index = 1; index <= lead.continuation_count; ++index)
        {
            const auto next = static_cast<std::uint8_t>(text[position + index]);
            if ((next & continuation_mask) != continuation_marker)
            {
                return etl::nullopt;
            }
            code_point = (code_point << continuation_bits) | (next & continuation_payload);
        }

        if (code_point < lead.smallest_code_point || code_point > last_code_point ||
            (code_point >= first_surrogate && code_point <= last_surrogate))
        {
            return etl::nullopt;
        }

        position += lead.continuation_count + 1;
        return code_point;
    }

    return etl::nullopt;
}

[[nodiscard]] bool is_control(std::uint32_t code_point)
{
    return code_point <= last_c0_control || code_point == delete_control ||
           (code_point >= first_c1_control && code_point <= last_c1_control) ||
           code_point == line_separator || code_point == paragraph_separator;
}

} // namespace

bool is_valid_caption(etl::string_view text)
{
    if (text.empty() || text.size() > max_caption_bytes)
    {
        return false;
    }
    if (text.front() == space || text.back() == space)
    {
        return false;
    }

    std::size_t position = 0;
    while (position < text.size())
    {
        const etl::optional<std::uint32_t> code_point = decode_code_point(text, position);
        if (!code_point || is_control(*code_point))
        {
            return false;
        }
    }

    return true;
}

} // namespace memento
