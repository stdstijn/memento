#include "shuffle_bag.hpp"

#include <algorithm>
#include <cstdint>

namespace memento
{

namespace
{

[[nodiscard]] std::size_t count_unshown(const ShownImages& shown, std::size_t image_count)
{
    std::size_t unshown = 0;

    for (std::size_t index = 0; index < image_count; ++index)
    {
        if (!shown.test(index))
        {
            ++unshown;
        }
    }

    return unshown;
}

} // namespace

etl::optional<std::size_t> draw_from_shuffle_bag(
    ShownImages& shown,
    std::size_t image_count,
    etl::optional<std::size_t> current_index,
    etl::random_xorshift& random)
{
    image_count = std::min(image_count, shown.size());

    if (image_count == 0)
    {
        return etl::nullopt;
    }

    // Bits past the end belong to images that no longer exist.
    for (std::size_t index = image_count; index < shown.size(); ++index)
    {
        shown.reset(index);
    }

    std::size_t unshown = count_unshown(shown, image_count);

    etl::optional<std::size_t> excluded_index;

    if (unshown == 0)
    {
        shown.reset();

        unshown = image_count;

        if (current_index && *current_index < image_count && image_count > 1)
        {
            --unshown;

            excluded_index = current_index;
        }
    }

    std::size_t remaining = random.range(0, unshown - 1);

    for (std::size_t index = 0; index < image_count; ++index)
    {
        if (shown.test(index) || (excluded_index && index == *excluded_index))
        {
            continue;
        }

        if (remaining == 0)
        {
            shown.set(index);
            return index;
        }

        --remaining;
    }

    return etl::nullopt;
}

void remove_from_shuffle_bag(ShownImages& shown, std::size_t removed_index)
{
    if (removed_index >= shown.size())
    {
        return;
    }

    for (std::size_t index = removed_index; index + 1 < shown.size(); ++index)
    {
        shown.set(index, shown.test(index + 1));
    }

    shown.reset(shown.size() - 1);
}

void insert_into_shuffle_bag(ShownImages& shown, std::size_t inserted_index)
{
    if (inserted_index >= shown.size())
    {
        return;
    }

    for (std::size_t index = shown.size() - 1; index > inserted_index; --index)
    {
        shown.set(index, shown.test(index - 1));
    }

    shown.reset(inserted_index);
}

} // namespace memento
