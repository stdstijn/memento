#include "image_manifest.hpp"
#include "image_store.hpp"

#include <unity.h>

#include <cstddef>
#include <string>

void test_manifest_supports_lookup_removal_and_capacity();
void test_image_store_validates_and_registers_images();
void test_image_store_deletion_preserves_manifest_and_frame_state();
void test_image_store_reports_missing_images_before_last_image_guard();

namespace
{

memento::ImageEntry make_entry(const std::string& id)
{
    memento::ImageEntry entry;
    entry.id.assign(id.data(), id.size());
    return entry;
}

} // namespace

void test_manifest_supports_lookup_removal_and_capacity()
{
    memento::ImageManifest manifest;

    TEST_ASSERT_EQUAL_UINT32(0, manifest.count());
    TEST_ASSERT_NULL(manifest.get("missing"));
    TEST_ASSERT_FALSE(manifest.index_of("missing").has_value());

    TEST_ASSERT_TRUE(manifest.add(make_entry("first")));
    TEST_ASSERT_TRUE(manifest.add(make_entry("second")));
    TEST_ASSERT_EQUAL_UINT32(2, manifest.count());
    TEST_ASSERT_TRUE(manifest.contains("first"));
    TEST_ASSERT_NOT_NULL(manifest.get("second"));
    TEST_ASSERT_EQUAL_UINT32(1, *manifest.index_of("second"));

    const auto removed_index = manifest.remove("first");
    TEST_ASSERT_TRUE(removed_index.has_value());
    TEST_ASSERT_EQUAL_UINT32(0, *removed_index);
    TEST_ASSERT_FALSE(manifest.remove("first").has_value());
    TEST_ASSERT_EQUAL_UINT32(1, manifest.count());
    TEST_ASSERT_EQUAL_STRING("second", manifest.list()[0].id.c_str());

    for (std::size_t index = manifest.count(); index < memento::max_images; ++index)
    {
        const std::string id = "image_" + std::to_string(index);
        TEST_ASSERT_TRUE(manifest.add(make_entry(id)));
    }

    TEST_ASSERT_TRUE(manifest.full());
    TEST_ASSERT_EQUAL_UINT32(memento::max_images, manifest.count());
    TEST_ASSERT_FALSE(manifest.add(make_entry("overflow")));
}

void test_image_store_validates_and_registers_images()
{
    memento::ImageManifest manifest;
    memento::ImageStore image_store(manifest);

    const auto invalid_id = image_store.add_image("../unsafe", 10, 20);
    TEST_ASSERT_FALSE(invalid_id.has_value());
    TEST_ASSERT_EQUAL_STRING("InvalidId", invalid_id.error().c_str());

    const auto added = image_store.add_image("photo_01", 1234, 5678);
    TEST_ASSERT_TRUE(added.has_value());
    TEST_ASSERT_EQUAL_STRING("photo_01", added->id.c_str());
    TEST_ASSERT_EQUAL_UINT32(1234, added->size_bytes);
    TEST_ASSERT_EQUAL_UINT32(5678, added->uploaded_at);
    TEST_ASSERT_TRUE(manifest.contains("photo_01"));

    const auto duplicate = image_store.add_image("photo_01", 1, 2);
    TEST_ASSERT_FALSE(duplicate.has_value());
    TEST_ASSERT_EQUAL_STRING("DuplicateId", duplicate.error().c_str());
    TEST_ASSERT_EQUAL_UINT32(1, manifest.count());

    for (std::size_t index = manifest.count(); index < memento::max_images; ++index)
    {
        const std::string id = "photo_" + std::to_string(index);
        TEST_ASSERT_TRUE(image_store.add_image(id.c_str(), 0, 0).has_value());
    }

    const auto full = image_store.add_image("one_too_many", 0, 0);
    TEST_ASSERT_FALSE(full.has_value());
    TEST_ASSERT_EQUAL_STRING("ManifestFull", full.error().c_str());
}

void test_image_store_deletion_preserves_manifest_and_frame_state()
{
    memento::ImageManifest manifest;
    memento::ImageStore image_store(manifest);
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
    TEST_ASSERT_FALSE(manifest.contains("current"));
    TEST_ASSERT_EQUAL_UINT32(2, manifest.count());
    TEST_ASSERT_TRUE(state.current_image_id.empty());
    TEST_ASSERT_TRUE(state.shown_images.test(0));
    TEST_ASSERT_TRUE(state.shown_images.test(1));
    TEST_ASSERT_FALSE(state.shown_images.test(2));
}

void test_image_store_reports_missing_images_before_last_image_guard()
{
    memento::ImageManifest manifest;
    memento::ImageStore image_store(manifest);
    TEST_ASSERT_TRUE(image_store.add_image("only", 0, 0).has_value());

    memento::FrameState state;
    const auto missing = image_store.delete_image("missing", state);
    TEST_ASSERT_FALSE(missing.has_value());
    TEST_ASSERT_EQUAL_STRING("NotFound", missing.error().c_str());

    const auto last_image = image_store.delete_image("only", state);
    TEST_ASSERT_FALSE(last_image.has_value());
    TEST_ASSERT_EQUAL_STRING("LastImage", last_image.error().c_str());
    TEST_ASSERT_TRUE(manifest.contains("only"));
}

void run_image_manifest_tests()
{
    RUN_TEST(test_manifest_supports_lookup_removal_and_capacity);
    RUN_TEST(test_image_store_validates_and_registers_images);
    RUN_TEST(test_image_store_deletion_preserves_manifest_and_frame_state);
    RUN_TEST(test_image_store_reports_missing_images_before_last_image_guard);
}
