#include "image_entry.hpp"

#include <etl/string_view.h>

namespace memento
{

namespace
{

constexpr etl::string_view raw_image_directory{"/memento/images/"};
constexpr etl::string_view raw_image_extension{".raw"};
constexpr etl::string_view display_image_extension{".bmp"};
constexpr etl::string_view thumb_image_directory{"/memento/thumbs/"};
constexpr etl::string_view thumb_image_extension{".thumb"};

static_assert(
    raw_image_directory.size() + max_image_id_length + raw_image_extension.size() <=
        max_image_path_length,
    "raw image path does not fit in ImagePath");

static_assert(
    thumb_image_directory.size() + max_image_id_length + thumb_image_extension.size() <=
        max_image_path_length,
    "thumb image path does not fit in ImagePath");

[[nodiscard]] bool is_valid_image_id_character(char character)
{
    return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9');
}

[[nodiscard]] ImagePath make_path(
    etl::string_view directory,
    etl::string_view id,
    etl::string_view extension)
{
    ImagePath path;

    path.append(directory.data(), directory.size());
    path.append(id.data(), id.size());
    path.append(extension.data(), extension.size());

    return path;
}

} // namespace

bool is_valid_image_id(etl::string_view id)
{
    if (id.empty() || id.size() > max_image_id_length)
    {
        return false;
    }

    for (const char character : id)
    {
        if (!is_valid_image_id_character(character))
        {
            return false;
        }
    }

    return true;
}

ImagePath raw_image_path(etl::string_view id)
{
    return make_path(raw_image_directory, id, raw_image_extension);
}

ImagePath display_image_path(etl::string_view id)
{
    return make_path(raw_image_directory, id, display_image_extension);
}

etl::optional<ImageId> image_id_from_display_file_name(etl::string_view file_name)
{
    if (!file_name.ends_with(display_image_extension))
    {
        return etl::nullopt;
    }

    const etl::string_view id =
        file_name.substr(0, file_name.size() - display_image_extension.size());

    if (!is_valid_image_id(id))
    {
        return etl::nullopt;
    }

    return ImageId(id.data(), id.size());
}

ImagePath thumb_image_path(etl::string_view id)
{
    return make_path(thumb_image_directory, id, thumb_image_extension);
}

} // namespace memento
