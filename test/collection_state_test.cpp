#include "collection_state.hpp"
#include "image_collection.hpp"

#include <unity.h>

#include <initializer_list>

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

void run_collection_state_tests()
{
    RUN_TEST(test_collection_fingerprint_follows_ordered_ids);
    RUN_TEST(test_collection_change_resets_only_collection_progress);
    RUN_TEST(test_collection_takes_the_picked_photo_once);
    RUN_TEST(test_collection_drops_a_picked_photo_that_is_gone);
}
