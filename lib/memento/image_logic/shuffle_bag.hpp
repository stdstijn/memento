#pragma once

#include "memento_types.hpp"

#include <etl/optional.h>
#include <etl/random.h>

#include <cstddef>

namespace memento
{

// Picks a random index in [0, image_count) that was not shown yet in the current round and marks
// it as shown. When every image was shown, a new round starts; `current_index` is excluded
// only from its first draw when there is more than one image, remaining eligible later.
[[nodiscard]] etl::optional<std::size_t> draw_from_shuffle_bag(
    ShownImages& shown,
    std::size_t image_count,
    etl::optional<std::size_t> current_index,
    etl::random_xorshift& random);

// Keeps the bag aligned with the collection after the entry at `removed_index` was erased.
void remove_from_shuffle_bag(ShownImages& shown, std::size_t removed_index);

// Keeps the bag aligned with the collection after an entry was inserted at `inserted_index`;
// the new entry starts unshown so it joins the current round.
void insert_into_shuffle_bag(ShownImages& shown, std::size_t inserted_index);

} // namespace memento
