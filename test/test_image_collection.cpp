#include "image_collection.hpp"
#include "image_store.hpp"

#include <unity.h>

#include <cstddef>
#include <string>

void test_collection_supports_lookup_removal_and_capacity();
void test_collection_sorted_insert_orders_ids_and_skips_duplicates();
void test_collection_sorted_insert_keeps_smallest_ids_when_full();
void test_image_store_validates_and_registers_images();
void test_image_store_deletion_preserves_collection_and_frame_state();
void test_image_store_reports_missing_images_and_deletes_the_last_one();

namespace
{

memento::ImageEntry make_entry(const std::string& id)
{
    memento::ImageEntry entry;
    entry.id.assign(id.data(), id.size());
    return entry;
}

} // namespace

void test_collection_supports_lookup_removal_and_capacity()
{
    memento::ImageCollection collection;

    TEST_ASSERT_EQUAL_UINT32(0, collection.count());
    TEST_ASSERT_NULL(collection.get("missing"));
    TEST_ASSERT_FALSE(collection.index_of("missing").has_value());

    TEST_ASSERT_TRUE(collection.add(make_entry("first")));
    TEST_ASSERT_TRUE(collection.add(make_entry("second")));
    TEST_ASSERT_EQUAL_UINT32(2, collection.count());
    TEST_ASSERT_TRUE(collection.contains("first"));
    TEST_ASSERT_NOT_NULL(collection.get("second"));
    TEST_ASSERT_EQUAL_UINT32(1, *collection.index_of("second"));

    const auto removed_index = collection.remove("first");
    TEST_ASSERT_TRUE(removed_index.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, *removed_index);
    TEST_ASSERT_FALSE(collection.remove("first").has_value());
    TEST_ASSERT_EQUAL_UINT32(1, collection.count());
    TEST_ASSERT_EQUAL_STRING("second", collection.list()[0].id.c_str());

    for (std::size_t index = collection.count(); index < memento::max_images; ++index)
    {
        const std::string id = "image_" + std::to_string(index);
        TEST_ASSERT_TRUE(collection.add(make_entry(id)));
    }

    TEST_ASSERT_TRUE(collection.full());
    TEST_ASSERT_EQUAL_UINT32(memento::max_images, collection.count());
    TEST_ASSERT_FALSE(collection.add(make_entry("overflow")));
}

void test_collection_sorted_insert_orders_ids_and_skips_duplicates()
{
    memento::ImageCollection collection;

    TEST_ASSERT_TRUE(collection.insert_sorted(make_entry("charlie")));
    TEST_ASSERT_TRUE(collection.insert_sorted(make_entry("alpha")));
    TEST_ASSERT_TRUE(collection.insert_sorted(make_entry("bravo")));
    TEST_ASSERT_TRUE(collection.insert_sorted(make_entry("alpha")));

    TEST_ASSERT_EQUAL_UINT32(3, collection.count());
    TEST_ASSERT_EQUAL_STRING("alpha", collection.list()[0].id.c_str());
    TEST_ASSERT_EQUAL_STRING("bravo", collection.list()[1].id.c_str());
    TEST_ASSERT_EQUAL_STRING("charlie", collection.list()[2].id.c_str());
}

void test_collection_sorted_insert_keeps_smallest_ids_when_full()
{
    memento::ImageCollection collection;

    // Insert in descending order so every insert lands at the front.
    for (std::size_t index = memento::max_images; index > 0; --index)
    {
        TEST_ASSERT_TRUE(
            collection.insert_sorted(make_entry("image_" + std::to_string(index + 100))));
    }

    TEST_ASSERT_TRUE(collection.full());
    const std::string largest = collection.list().back().id.c_str();

    TEST_ASSERT_FALSE(collection.insert_sorted(make_entry("zzz")));
    TEST_ASSERT_FALSE(collection.contains("zzz"));

    TEST_ASSERT_FALSE(collection.insert_sorted(make_entry("aaa")));
    TEST_ASSERT_EQUAL_UINT32(memento::max_images, collection.count());
    TEST_ASSERT_EQUAL_STRING("aaa", collection.list()[0].id.c_str());
    TEST_ASSERT_FALSE(collection.contains(largest.c_str()));

    for (std::size_t index = 1; index < collection.count(); ++index)
    {
        TEST_ASSERT_TRUE(
            etl::string_view(collection.list()[index - 1].id) <
            etl::string_view(collection.list()[index].id));
    }
}

void test_image_store_validates_and_registers_images()
{
    memento::ImageCollection collection;
    memento::ImageStore image_store(collection);

    const auto invalid_id = image_store.add_image("../unsafe", 10, 20);
    TEST_ASSERT_FALSE(invalid_id.has_value());
    TEST_ASSERT_EQUAL_STRING("InvalidId", invalid_id.error().c_str());

    const auto added = image_store.add_image("photo01", 1234, 5678);
    TEST_ASSERT_TRUE(added.has_value());
    TEST_ASSERT_EQUAL_STRING("photo01", added->id.c_str());
    TEST_ASSERT_EQUAL_UINT32(1234, added->size_bytes);
    TEST_ASSERT_EQUAL_UINT32(5678, added->uploaded_at);
    TEST_ASSERT_TRUE(collection.contains("photo01"));

    const auto duplicate = image_store.add_image("photo01", 1, 2);
    TEST_ASSERT_FALSE(duplicate.has_value());
    TEST_ASSERT_EQUAL_STRING("DuplicateId", duplicate.error().c_str());
    TEST_ASSERT_EQUAL_UINT32(1, collection.count());

    for (std::size_t index = collection.count(); index < memento::max_images; ++index)
    {
        const std::string id = "photo" + std::to_string(index);
        TEST_ASSERT_TRUE(image_store.add_image(id.c_str(), 0, 0).has_value());
    }

    const auto full = image_store.add_image("onetoomany", 0, 0);
    TEST_ASSERT_FALSE(full.has_value());
    TEST_ASSERT_EQUAL_STRING("CollectionFull", full.error().c_str());
}

void test_image_store_deletion_preserves_collection_and_frame_state()
{
    memento::ImageCollection collection;
    memento::ImageStore image_store(collection);
    TEST_ASSERT_TRUE(image_store.add_image("first", 0, 0).has_value());
    TEST_ASSERT_TRUE(image_store.add_image("current", 0, 0).has_value());
    TEST_ASSERT_TRUE(image_store.add_image("last", 0, 0).has_value());

    memento::FrameState state;
    state.current_image_id = "current";
    state.shown_images.set(0);
    state.shown_images.set(1);
    state.shown_images.set(2);

    const auto deleted = image_store.delete_image("current", state);
    TEST_ASSERT_TRUE(deleted.has_value());
    TEST_ASSERT_FALSE(collection.contains("current"));
    TEST_ASSERT_EQUAL_UINT32(2, collection.count());
    TEST_ASSERT_TRUE(state.current_image_id.empty());
    TEST_ASSERT_TRUE(state.shown_images.test(0));
    TEST_ASSERT_TRUE(state.shown_images.test(1));
    TEST_ASSERT_FALSE(state.shown_images.test(2));
    TEST_ASSERT_EQUAL_UINT32(collection.fingerprint(), state.collection_fingerprint);
}

void test_image_store_reports_missing_images_and_deletes_the_last_one()
{
    memento::ImageCollection collection;
    memento::ImageStore image_store(collection);
    TEST_ASSERT_TRUE(image_store.add_image("only", 0, 0).has_value());

    memento::FrameState state;
    const auto missing = image_store.delete_image("missing", state);
    TEST_ASSERT_FALSE(missing.has_value());
    TEST_ASSERT_EQUAL_STRING("NotFound", missing.error().c_str());

    const auto last_image = image_store.delete_image("only", state);
    TEST_ASSERT_TRUE(last_image.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, collection.count());
    TEST_ASSERT_EQUAL_UINT32(collection.fingerprint(), state.collection_fingerprint);
}

void run_image_collection_tests()
{
    RUN_TEST(test_collection_supports_lookup_removal_and_capacity);
    RUN_TEST(test_collection_sorted_insert_orders_ids_and_skips_duplicates);
    RUN_TEST(test_collection_sorted_insert_keeps_smallest_ids_when_full);
    RUN_TEST(test_image_store_validates_and_registers_images);
    RUN_TEST(test_image_store_deletion_preserves_collection_and_frame_state);
    RUN_TEST(test_image_store_reports_missing_images_and_deletes_the_last_one);
}
