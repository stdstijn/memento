#include "shuffle_bag.hpp"

#include <etl/random.h>
#include <unity.h>

#include <array>
#include <cstddef>

void test_shuffle_bag_draws_each_image_once_per_round();
void test_shuffle_bag_handles_empty_and_single_image_sets();
void test_shuffle_bag_clears_removed_images_after_collection_shrink();
void test_shuffle_bag_removal_keeps_indices_aligned();
void test_shuffle_bag_insertion_keeps_indices_aligned();
void test_shuffle_bag_insertion_handles_edges();

void test_shuffle_bag_draws_each_image_once_per_round()
{
    constexpr std::size_t image_counts[]{1, 2, 3, 4, 7, 16, memento::max_images};

    for (const std::size_t image_count : image_counts)
    {
        memento::ShownImages shown;
        etl::random_xorshift random(0x12345678U);
        etl::optional<std::size_t> current_index;
        for (std::size_t round = 0; round < 5; ++round)
        {
            std::array<bool, memento::max_images> selected{};
            for (std::size_t draw = 0; draw < image_count; ++draw)
            {
                const auto index =
                    memento::draw_from_shuffle_bag(shown, image_count, current_index, random);

                TEST_ASSERT_TRUE(index.has_value());
                TEST_ASSERT_TRUE(*index < image_count);
                TEST_ASSERT_FALSE(selected[*index]);
                TEST_ASSERT_EQUAL_UINT32(draw + 1, shown.count());
                if (draw == 0 && current_index && image_count > 1)
                {
                    TEST_ASSERT_NOT_EQUAL(*current_index, *index);
                }

                selected[*index] = true;
                current_index = index;
            }

            for (std::size_t index = 0; index < image_count; ++index)
            {
                TEST_ASSERT_TRUE(selected[index]);
            }
        }
    }
}

void test_shuffle_bag_handles_empty_and_single_image_sets()
{
    memento::ShownImages shown;
    etl::random_xorshift random(42);

    TEST_ASSERT_FALSE(memento::draw_from_shuffle_bag(shown, 0, etl::nullopt, random).has_value());

    const auto first_draw = memento::draw_from_shuffle_bag(shown, 1, etl::nullopt, random);
    TEST_ASSERT_TRUE(first_draw.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, *first_draw);

    const auto next_round = memento::draw_from_shuffle_bag(shown, 1, *first_draw, random);
    TEST_ASSERT_TRUE(next_round.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, *next_round);
}

void test_shuffle_bag_clears_removed_images_after_collection_shrink()
{
    memento::ShownImages shown;
    etl::random_xorshift random(7);
    shown.set(1);
    shown.set(10);
    shown.set(127);

    const auto index = memento::draw_from_shuffle_bag(shown, 3, etl::nullopt, random);

    TEST_ASSERT_TRUE(index.has_value());
    TEST_ASSERT_FALSE(shown.test(10));
    TEST_ASSERT_FALSE(shown.test(127));
}

void test_shuffle_bag_removal_keeps_indices_aligned()
{
    memento::ShownImages shown;
    shown.set(0);
    shown.set(1);
    shown.set(3);
    shown.set(4);

    memento::remove_from_shuffle_bag(shown, 1);

    TEST_ASSERT_TRUE(shown.test(0));
    TEST_ASSERT_TRUE(shown.test(2));
    TEST_ASSERT_TRUE(shown.test(3));
    TEST_ASSERT_FALSE(shown.test(1));
    TEST_ASSERT_FALSE(shown.test(shown.size() - 1));

    memento::remove_from_shuffle_bag(shown, shown.size());
    TEST_ASSERT_TRUE(shown.test(2));
}

void test_shuffle_bag_insertion_keeps_indices_aligned()
{
    memento::ShownImages shown;
    shown.set(0);
    shown.set(1);
    shown.set(3);

    memento::insert_into_shuffle_bag(shown, 1);

    TEST_ASSERT_TRUE(shown.test(0));
    TEST_ASSERT_FALSE(shown.test(1));
    TEST_ASSERT_TRUE(shown.test(2));
    TEST_ASSERT_FALSE(shown.test(3));
    TEST_ASSERT_TRUE(shown.test(4));
    TEST_ASSERT_EQUAL_UINT32(3, shown.count());

    const auto inserted = shown;
    memento::remove_from_shuffle_bag(shown, 1);
    memento::insert_into_shuffle_bag(shown, 1);
    TEST_ASSERT_TRUE(inserted == shown);
}

void test_shuffle_bag_insertion_handles_edges()
{
    memento::ShownImages shown;
    shown.set(0);
    shown.set(shown.size() - 2);
    shown.set(shown.size() - 1);

    memento::insert_into_shuffle_bag(shown, 0);

    TEST_ASSERT_FALSE(shown.test(0));
    TEST_ASSERT_TRUE(shown.test(1));
    TEST_ASSERT_TRUE(shown.test(shown.size() - 1));
    TEST_ASSERT_EQUAL_UINT32(2, shown.count());

    memento::insert_into_shuffle_bag(shown, shown.size() - 1);
    TEST_ASSERT_FALSE(shown.test(shown.size() - 1));
    TEST_ASSERT_EQUAL_UINT32(1, shown.count());

    memento::insert_into_shuffle_bag(shown, shown.size());
    TEST_ASSERT_TRUE(shown.test(1));
    TEST_ASSERT_EQUAL_UINT32(1, shown.count());
}

void run_shuffle_bag_tests()
{
    RUN_TEST(test_shuffle_bag_draws_each_image_once_per_round);
    RUN_TEST(test_shuffle_bag_handles_empty_and_single_image_sets);
    RUN_TEST(test_shuffle_bag_clears_removed_images_after_collection_shrink);
    RUN_TEST(test_shuffle_bag_removal_keeps_indices_aligned);
    RUN_TEST(test_shuffle_bag_insertion_keeps_indices_aligned);
    RUN_TEST(test_shuffle_bag_insertion_handles_edges);
}
