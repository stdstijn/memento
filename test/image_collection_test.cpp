#include "image_collection.hpp"

#include <unity.h>

#include <cstddef>
#include <string>

void test_collection_supports_lookup_removal_and_capacity();
void test_collection_sorted_insert_orders_ids_and_skips_duplicates();
void test_collection_sorted_insert_keeps_smallest_ids_when_full();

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

void run_image_collection_tests()
{
    RUN_TEST(test_collection_supports_lookup_removal_and_capacity);
    RUN_TEST(test_collection_sorted_insert_orders_ids_and_skips_duplicates);
    RUN_TEST(test_collection_sorted_insert_keeps_smallest_ids_when_full);
}
