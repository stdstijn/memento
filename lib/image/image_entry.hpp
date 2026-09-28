#pragma once

#include <cstdint>
#include <string>

namespace memento
{

struct ImageEntry
{
    std::string id;
    std::string raw_path;
    std::string thumb_path;
    std::uint32_t size_bytes = 0;
    std::uint32_t uploaded_at = 0;
};

} // namespace memento
