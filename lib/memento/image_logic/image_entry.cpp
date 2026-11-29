#include "image_entry.hpp"

#include <etl/string_view.h>

namespace memento
{

namespace
{

constexpr etl::string_view display_image_directory{"/memento/images/"};
constexpr etl::string_view display_image_extension{".bmp"};
constexpr etl::string_view upload_temp_extension{".tmp"};
constexpr etl::string_view thumbnail_directory{"/memento/thumbs/"};
constexpr etl::string_view thumbnail_extension{".jpg"};
constexpr etl::string_view preview_extension{".png"};
constexpr etl::string_view caption_directory{"/memento/captions/"};
constexpr etl::string_view caption_extension{".txt"};

static_assert(
    display_image_directory.size() + max_image_id_length + display_image_extension.size() <=
        max_image_path_length,
    "display image path does not fit in ImagePath");
static_assert(
    display_image_directory.size() + max_image_id_length + upload_temp_extension.size() <=
        max_image_path_length,
    "upload temp path does not fit in ImagePath");
static_assert(
    thumbnail_directory.size() + max_image_id_length + thumbnail_extension.size() <=
        max_image_path_length,
    "thumbnail path does not fit in ImagePath");
static_assert(
    thumbnail_directory.size() + max_image_id_length + preview_extension.size() <=
        max_image_path_length,
    "preview path does not fit in ImagePath");
static_assert(
    thumbnail_directory.size() + max_image_id_length + upload_temp_extension.size() <=
        max_image_path_length,
    "thumbnail temp path does not fit in ImagePath");
static_assert(
    caption_directory.size() + max_image_id_length + caption_extension.size() <=
        max_image_path_length,
    "caption path does not fit in ImagePath");
static_assert(
    caption_directory.size() + max_image_id_length + upload_temp_extension.size() <=
        max_image_path_length,
    "caption temp path does not fit in ImagePath");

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

[[nodiscard]] etl::optional<ImageId> image_id_from_file_name(
    etl::string_view file_name,
    etl::string_view extension)
{
    if (!file_name.ends_with(extension))
    {
        return etl::nullopt;
    }

    const etl::string_view id = file_name.substr(0, file_name.size() - extension.size());

    if (!is_valid_image_id(id))
    {
        return etl::nullopt;
    }

    return ImageId(id.data(), id.size());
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

ImagePath display_image_path(etl::string_view id)
{
    return make_path(display_image_directory, id, display_image_extension);
}

ImagePath upload_temp_path(etl::string_view id)
{
    return make_path(display_image_directory, id, upload_temp_extension);
}

etl::optional<ImageId> image_id_from_display_file_name(etl::string_view file_name)
{
    return image_id_from_file_name(file_name, display_image_extension);
}

etl::optional<ImageId> image_id_from_upload_temp_file_name(etl::string_view file_name)
{
    return image_id_from_file_name(file_name, upload_temp_extension);
}

ImagePath thumbnail_path(etl::string_view id)
{
    return make_path(thumbnail_directory, id, thumbnail_extension);
}

ImagePath preview_path(etl::string_view id)
{
    return make_path(thumbnail_directory, id, preview_extension);
}

ImagePath thumbnail_temp_path(etl::string_view id)
{
    return make_path(thumbnail_directory, id, upload_temp_extension);
}

ImagePath caption_path(etl::string_view id)
{
    return make_path(caption_directory, id, caption_extension);
}

ImagePath caption_temp_path(etl::string_view id)
{
    return make_path(caption_directory, id, upload_temp_extension);
}

etl::optional<ImageId> image_id_from_thumbnail_file_name(etl::string_view file_name)
{
    return image_id_from_file_name(file_name, thumbnail_extension);
}

} // namespace memento
