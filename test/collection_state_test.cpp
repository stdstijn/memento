#include "collection_state.hpp"
#include "image_collection.hpp"

#include <unity.h>

#include <cstddef>
#include <initializer_list>
#include <string>

namespace
{

void fill(memento::ImageCollection& collection, std::initializer_list<const char*> ids)
{
    collection.clear();

    for (const char* id : ids)
    {
        memento::ImageEntry entry;
        entry.id = id;
        TEST_ASSERT_TRUE(collection.insert_sorted(entry));
    }
}

} // namespace

void test_collection_fingerprint_follows_ordered_ids()
{
    memento::ImageCollection collection;
    fill(collection, {"first", "second"});
    const auto original = collection.fingerprint();

    fill(collection, {"first", "second"});
    TEST_ASSERT_EQUAL_HEX32(original, collection.fingerprint());

    fill(collection, {"first", "third"});
    TEST_ASSERT_NOT_EQUAL(original, collection.fingerprint());

    fill(collection, {"first"});
    TEST_ASSERT_NOT_EQUAL(original, collection.fingerprint());
}

void test_collection_change_resets_only_collection_progress()
{
    memento::ImageCollection collection;
    fill(collection, {"first", "second"});

    memento::FrameState state;
    state.interval_seconds = 60;
    state.sequence_number = 5;
    state.current_image_id = "second";
    state.shown_images.set(1);

    TEST_ASSERT_TRUE(memento::reconcile_collection(state, collection));
    TEST_ASSERT_TRUE(state.shown_images.none());
    TEST_ASSERT_EQUAL_STRING("second", state.current_image_id.c_str());
    TEST_ASSERT_EQUAL_UINT32(60, state.interval_seconds);
    TEST_ASSERT_EQUAL_UINT32(5, state.sequence_number);

    state.shown_images.set(1);
    TEST_ASSERT_FALSE(memento::reconcile_collection(state, collection));
    TEST_ASSERT_TRUE(state.shown_images.test(1));

    fill(collection, {"first"});
    TEST_ASSERT_TRUE(memento::reconcile_collection(state, collection));
    TEST_ASSERT_TRUE(state.current_image_id.empty());
    TEST_ASSERT_TRUE(state.shown_images.none());
}

void test_collection_takes_the_picked_photo_once()
{
    memento::ImageCollection collection;
    fill(collection, {"first", "second", "third"});

    memento::FrameState state;
    state.next_image_id = "second";

    const auto picked = memento::take_next_image(state, collection);
    TEST_ASSERT_TRUE(picked.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, picked.value_or(0));
    TEST_ASSERT_TRUE(state.shown_images.test(1));
    TEST_ASSERT_EQUAL_UINT32(1, state.shown_images.count());
    TEST_ASSERT_TRUE(state.next_image_id.empty());

    TEST_ASSERT_FALSE(memento::take_next_image(state, collection).has_value());
    TEST_ASSERT_EQUAL_UINT32(1, state.shown_images.count());
}

void test_collection_drops_a_picked_photo_that_is_gone()
{
    memento::ImageCollection collection;
    fill(collection, {"first", "second"});

    memento::FrameState state;
    state.next_image_id = "removed";

    TEST_ASSERT_FALSE(memento::take_next_image(state, collection).has_value());
    TEST_ASSERT_TRUE(state.next_image_id.empty());
    TEST_ASSERT_TRUE(state.shown_images.none());
}

void test_collection_adds_photos_and_refuses_duplicates_and_a_full_collection()
{
    memento::ImageCollection collection;
    memento::FrameState state;

    TEST_ASSERT_TRUE(memento::add_image(state, collection, "photo01"));
    TEST_ASSERT_TRUE(collection.contains("photo01"));

    TEST_ASSERT_FALSE(memento::add_image(state, collection, "photo01"));
    TEST_ASSERT_EQUAL_UINT32(1, collection.count());

    for (std::size_t index = collection.count(); index < memento::max_images; ++index)
    {
        const std::string id = "photo" + std::to_string(index);
        TEST_ASSERT_TRUE(memento::add_image(state, collection, id.c_str()));
    }

    const auto fingerprint_when_full = state.collection_fingerprint;

    TEST_ASSERT_FALSE(memento::add_image(state, collection, "aaa"));
    TEST_ASSERT_FALSE(collection.contains("aaa"));
    TEST_ASSERT_EQUAL_UINT32(memento::max_images, collection.count());
    TEST_ASSERT_EQUAL_UINT32(fingerprint_when_full, state.collection_fingerprint);
}

void test_collection_add_keeps_sorted_order_and_shuffle_round()
{
    memento::ImageCollection collection;
    memento::FrameState state;

    TEST_ASSERT_TRUE(memento::add_image(state, collection, "c"));
    TEST_ASSERT_TRUE(memento::add_image(state, collection, "a"));

    state.current_image_id = "c";
    state.shown_images.set(1);

    TEST_ASSERT_TRUE(memento::add_image(state, collection, "b"));

    TEST_ASSERT_EQUAL_STRING("a", collection.list()[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("b", collection.list()[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("c", collection.list()[2].id.c_str());

    TEST_ASSERT_FALSE(state.shown_images.test(1));
    TEST_ASSERT_TRUE(state.shown_images.test(2));
    TEST_ASSERT_EQUAL_UINT32(1, state.shown_images.count());
    TEST_ASSERT_EQUAL_STRING("c", state.current_image_id.c_str());

    TEST_ASSERT_EQUAL_UINT32(collection.fingerprint(), state.collection_fingerprint);
    TEST_ASSERT_FALSE(memento::reconcile_collection(state, collection));
}

void test_collection_deletion_preserves_collection_and_frame_state()
{
    memento::ImageCollection collection;
    memento::FrameState state;

    TEST_ASSERT_TRUE(memento::add_image(state, collection, "first"));
    TEST_ASSERT_TRUE(memento::add_image(state, collection, "current"));
    TEST_ASSERT_TRUE(memento::add_image(state, collection, "last"));

    state.current_image_id = "current";
    state.next_image_id = "first";
    state.shown_images.set(0);
    state.shown_images.set(1);
    state.shown_images.set(2);

    TEST_ASSERT_TRUE(memento::delete_image(state, collection, "current"));
    TEST_ASSERT_FALSE(collection.contains("current"));
    TEST_ASSERT_EQUAL_UINT32(2, collection.count());

    TEST_ASSERT_TRUE(state.current_image_id.empty());
    TEST_ASSERT_EQUAL_STRING("first", state.next_image_id.c_str());
    TEST_ASSERT_TRUE(state.shown_images.test(0));
    TEST_ASSERT_TRUE(state.shown_images.test(1));
    TEST_ASSERT_FALSE(state.shown_images.test(2));
    TEST_ASSERT_EQUAL_UINT32(collection.fingerprint(), state.collection_fingerprint);
}

void test_collection_deletion_reports_missing_photos_and_deletes_the_last_one()
{
    memento::ImageCollection collection;
    memento::FrameState state;

    TEST_ASSERT_TRUE(memento::add_image(state, collection, "only"));

    TEST_ASSERT_FALSE(memento::delete_image(state, collection, "missing"));
    TEST_ASSERT_EQUAL_UINT32(1, collection.count());

    TEST_ASSERT_TRUE(memento::delete_image(state, collection, "only"));
    TEST_ASSERT_EQUAL_UINT32(0, collection.count());
    TEST_ASSERT_EQUAL_UINT32(collection.fingerprint(), state.collection_fingerprint);
}

void test_collection_deleting_the_picked_photo_clears_the_pick()
{
    memento::ImageCollection collection;
    memento::FrameState state;

    TEST_ASSERT_TRUE(memento::add_image(state, collection, "current"));
    TEST_ASSERT_TRUE(memento::add_image(state, collection, "picked"));

    state.current_image_id = "current";
    state.next_image_id = "picked";

    TEST_ASSERT_TRUE(memento::delete_image(state, collection, "picked"));
    TEST_ASSERT_TRUE(state.next_image_id.empty());
    TEST_ASSERT_EQUAL_STRING("current", state.current_image_id.c_str());
}

void test_selection_takes_the_portal_pick_once_and_records_it()
{
    memento::ImageCollection collection;
    fill(collection, {"first", "second", "third"});
    memento::FrameState state;
    state.next_image_id = "second";
    etl::random_xorshift random(1234);

    const auto selected = memento::select_next_image(state, collection, random);
    TEST_ASSERT_TRUE(selected.has_value());
    TEST_ASSERT_EQUAL_UINT32(1, *selected);
    TEST_ASSERT_EQUAL_STRING("second", state.current_image_id.c_str());
    TEST_ASSERT_TRUE(state.next_image_id.empty());
    TEST_ASSERT_EQUAL_UINT32(1, state.shown_images.count());
}

void test_selection_draws_every_photo_once_per_round_and_records_the_current()
{
    memento::ImageCollection collection;
    fill(collection, {"first", "second", "third"});
    memento::FrameState state;
    etl::random_xorshift random(4321);

    bool drawn[3] = {false, false, false};
    for (int step = 0; step < 3; ++step)
    {
        const auto selected = memento::select_next_image(state, collection, random);
        TEST_ASSERT_TRUE(selected.has_value());
        TEST_ASSERT_FALSE(drawn[*selected]);
        drawn[*selected] = true;
        TEST_ASSERT_EQUAL_STRING(
            collection.list()[*selected].id.c_str(),
            state.current_image_id.c_str());
    }

    TEST_ASSERT_EQUAL_UINT32(3, state.shown_images.count());
}

void test_selection_draws_when_the_pick_is_gone()
{
    memento::ImageCollection collection;
    fill(collection, {"first", "second"});
    memento::FrameState state;
    state.next_image_id = "removed";
    etl::random_xorshift random(99);

    const auto selected = memento::select_next_image(state, collection, random);
    TEST_ASSERT_TRUE(selected.has_value());
    TEST_ASSERT_TRUE(state.next_image_id.empty());
    TEST_ASSERT_EQUAL_UINT32(1, state.shown_images.count());
}

void test_selection_of_an_empty_collection_is_nothing()
{
    memento::ImageCollection collection;
    memento::FrameState state;
    state.next_image_id = "anything";
    etl::random_xorshift random(7);

    TEST_ASSERT_FALSE(memento::select_next_image(state, collection, random).has_value());
    TEST_ASSERT_TRUE(state.current_image_id.empty());
}

void run_collection_state_tests()
{
    RUN_TEST(test_collection_fingerprint_follows_ordered_ids);
    RUN_TEST(test_collection_change_resets_only_collection_progress);
    RUN_TEST(test_collection_takes_the_picked_photo_once);
    RUN_TEST(test_collection_drops_a_picked_photo_that_is_gone);
    RUN_TEST(test_selection_takes_the_portal_pick_once_and_records_it);
    RUN_TEST(test_selection_draws_every_photo_once_per_round_and_records_the_current);
    RUN_TEST(test_selection_draws_when_the_pick_is_gone);
    RUN_TEST(test_selection_of_an_empty_collection_is_nothing);
    RUN_TEST(test_collection_adds_photos_and_refuses_duplicates_and_a_full_collection);
    RUN_TEST(test_collection_add_keeps_sorted_order_and_shuffle_round);
    RUN_TEST(test_collection_deletion_preserves_collection_and_frame_state);
    RUN_TEST(test_collection_deletion_reports_missing_photos_and_deletes_the_last_one);
    RUN_TEST(test_collection_deleting_the_picked_photo_clears_the_pick);
}
