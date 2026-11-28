#include "collection_state.hpp"
#include "display_bmp.hpp"
#include "image_collection.hpp"
#include "image_store.hpp"

#include <unity.h>

#include <cstddef>
#include <string>

void test_image_store_validates_and_registers_images();
void test_image_store_add_keeps_sorted_order_and_shuffle_round();
void test_image_store_deletion_preserves_collection_and_frame_state();
void test_image_store_reports_missing_images_and_deletes_the_last_one();
void test_image_store_deleting_the_picked_photo_clears_the_pick();

void test_image_store_validates_and_registers_images()
{
    memento::ImageCollection collection;
    memento::ImageStore image_store(collection);
    memento::FrameState state;

    const auto invalid_id = image_store.add_image("../unsafe", state);
    TEST_ASSERT_FALSE(invalid_id.has_value());
    TEST_ASSERT_EQUAL_STRING("InvalidId", invalid_id.error().c_str());

    const auto added = image_store.add_image("photo01", state);
    TEST_ASSERT_TRUE(added.has_value());
    TEST_ASSERT_EQUAL_STRING("photo01", added->id.c_str());
    TEST_ASSERT_EQUAL_UINT32(memento::display_bmp_size, added->size_bytes);
    TEST_ASSERT_EQUAL_UINT32(0, added->uploaded_at);
    TEST_ASSERT_TRUE(collection.contains("photo01"));

    const auto duplicate = image_store.add_image("photo01", state);
    TEST_ASSERT_FALSE(duplicate.has_value());
    TEST_ASSERT_EQUAL_STRING("DuplicateId", duplicate.error().c_str());
    TEST_ASSERT_EQUAL_UINT32(1, collection.count());

    for (std::size_t index = collection.count(); index < memento::max_images; ++index)
    {
        const std::string id = "photo" + std::to_string(index);
        TEST_ASSERT_TRUE(image_store.add_image(id.c_str(), state).has_value());
    }

    const auto fingerprint_when_full = state.collection_fingerprint;

    const auto full = image_store.add_image("aaa", state);
    TEST_ASSERT_FALSE(full.has_value());
    TEST_ASSERT_EQUAL_STRING("CollectionFull", full.error().c_str());
    TEST_ASSERT_FALSE(collection.contains("aaa"));
    TEST_ASSERT_EQUAL_UINT32(memento::max_images, collection.count());
    TEST_ASSERT_EQUAL_UINT32(fingerprint_when_full, state.collection_fingerprint);
}

void test_image_store_add_keeps_sorted_order_and_shuffle_round()
{
    memento::ImageCollection collection;
    memento::ImageStore image_store(collection);
    memento::FrameState state;

    TEST_ASSERT_TRUE(image_store.add_image("c", state).has_value());
    TEST_ASSERT_TRUE(image_store.add_image("a", state).has_value());

    state.current_image_id = "c";
    state.shown_images.set(1);

    TEST_ASSERT_TRUE(image_store.add_image("b", state).has_value());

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

void test_image_store_deletion_preserves_collection_and_frame_state()
{
    memento::ImageCollection collection;
    memento::ImageStore image_store(collection);
    memento::FrameState state;

    TEST_ASSERT_TRUE(image_store.add_image("first", state).has_value());
    TEST_ASSERT_TRUE(image_store.add_image("current", state).has_value());
    TEST_ASSERT_TRUE(image_store.add_image("last", state).has_value());

    state.current_image_id = "current";
    state.next_image_id = "first";
    state.shown_images.set(0);
    state.shown_images.set(1);
    state.shown_images.set(2);

    const auto deleted = image_store.delete_image("current", state);
    TEST_ASSERT_TRUE(deleted.has_value());
    TEST_ASSERT_FALSE(collection.contains("current"));
    TEST_ASSERT_EQUAL_UINT32(2, collection.count());

    TEST_ASSERT_TRUE(state.current_image_id.empty());
    TEST_ASSERT_EQUAL_STRING("first", state.next_image_id.c_str());
    TEST_ASSERT_TRUE(state.shown_images.test(0));
    TEST_ASSERT_TRUE(state.shown_images.test(1));
    TEST_ASSERT_FALSE(state.shown_images.test(2));
    TEST_ASSERT_EQUAL_UINT32(collection.fingerprint(), state.collection_fingerprint);
}

void test_image_store_reports_missing_images_and_deletes_the_last_one()
{
    memento::ImageCollection collection;
    memento::ImageStore image_store(collection);
    memento::FrameState state;

    TEST_ASSERT_TRUE(image_store.add_image("only", state).has_value());

    const auto missing = image_store.delete_image("missing", state);
    TEST_ASSERT_FALSE(missing.has_value());
    TEST_ASSERT_EQUAL_STRING("NotFound", missing.error().c_str());

    const auto last_image = image_store.delete_image("only", state);
    TEST_ASSERT_TRUE(last_image.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, collection.count());
    TEST_ASSERT_EQUAL_UINT32(collection.fingerprint(), state.collection_fingerprint);
}

void test_image_store_deleting_the_picked_photo_clears_the_pick()
{
    memento::ImageCollection collection;
    memento::ImageStore image_store(collection);
    memento::FrameState state;

    TEST_ASSERT_TRUE(image_store.add_image("current", state).has_value());
    TEST_ASSERT_TRUE(image_store.add_image("picked", state).has_value());

    state.current_image_id = "current";
    state.next_image_id = "picked";

    TEST_ASSERT_TRUE(image_store.delete_image("picked", state).has_value());
    TEST_ASSERT_TRUE(state.next_image_id.empty());
    TEST_ASSERT_EQUAL_STRING("current", state.current_image_id.c_str());
}

void run_image_store_tests()
{
    RUN_TEST(test_image_store_validates_and_registers_images);
    RUN_TEST(test_image_store_add_keeps_sorted_order_and_shuffle_round);
    RUN_TEST(test_image_store_deletion_preserves_collection_and_frame_state);
    RUN_TEST(test_image_store_reports_missing_images_and_deletes_the_last_one);
    RUN_TEST(test_image_store_deleting_the_picked_photo_clears_the_pick);
}
