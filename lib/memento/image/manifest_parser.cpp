#include "manifest_parser.hpp"

namespace memento
{

ManifestParser::ManifestParser(ImageManifest& destination)
    : destination(destination)
{
    destination.clear();
}

etl::expected<void, ManifestError> ManifestParser::append(char byte)
{
    if (byte != '\n')
    {
        if (line.full())
        {
            return etl::unexpected<ManifestError>(ManifestError::InvalidId);
        }

        line.push_back(byte);

        return {};
    }

    const etl::string_view text(line.data(), line.size());

    if (!header_read)
    {
        if (text != manifest_header)
        {
            return etl::unexpected<ManifestError>(ManifestError::UnsupportedVersion);
        }

        header_read = true;
    }
    else
    {
        if (!is_valid_image_id(text))
        {
            return etl::unexpected<ManifestError>(ManifestError::InvalidId);
        }
        if (destination.contains(text))
        {
            return etl::unexpected<ManifestError>(ManifestError::DuplicateId);
        }

        ImageEntry entry;
        entry.id = line;

        if (!destination.add(entry))
        {
            return etl::unexpected<ManifestError>(ManifestError::Full);
        }
    }

    line.clear();

    return {};
}

etl::expected<void, ManifestError> ManifestParser::finish() const
{
    if (!header_read || !line.empty())
    {
        return etl::unexpected<ManifestError>(ManifestError::Truncated);
    }

    return {};
}

} // namespace memento
