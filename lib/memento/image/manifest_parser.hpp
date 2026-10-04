#pragma once

#include "image_manifest.hpp"

#include <etl/enum_type.h>
#include <etl/expected.h>
#include <etl/string_view.h>

#include <cstdint>

namespace memento
{

inline constexpr etl::string_view manifest_header{"MEMENTO_MANIFEST_V1"};
inline constexpr std::size_t max_manifest_size =
    manifest_header.size() + 1 + max_images * (max_image_id_length + 1);

struct ManifestError
{
    enum enum_type
    {
        UnsupportedVersion,
        InvalidId,
        DuplicateId,
        Full,
        Truncated,
    };

    ETL_DECLARE_ENUM_TYPE(ManifestError, std::uint8_t)
    ETL_ENUM_TYPE(UnsupportedVersion, "UnsupportedVersion")
    ETL_ENUM_TYPE(InvalidId, "InvalidId")
    ETL_ENUM_TYPE(DuplicateId, "DuplicateId")
    ETL_ENUM_TYPE(Full, "Full")
    ETL_ENUM_TYPE(Truncated, "Truncated")
    ETL_END_ENUM_TYPE
};

// Parses into a staging manifest; the SD adapter publishes it only after finish succeeds.
class ManifestParser
{
public:
    explicit ManifestParser(ImageManifest& destination);

    [[nodiscard]] etl::expected<void, ManifestError> append(char byte);
    [[nodiscard]] etl::expected<void, ManifestError> finish() const;

private:
    ImageManifest& destination;

    ImageId line;

    bool header_read = false;
};

} // namespace memento
