#include "image_entry.hpp"

#include <etl/string_view.h>
#include <unity.h>

#include <cstring>
#include <string>

void test_image_id_validation_covers_boundaries_and_invalid_characters();
void test_image_paths_are_derived_from_ids();
void test_display_file_names_map_to_ids();
void test_upload_temp_file_names_map_to_ids();
void test_thumbnail_paths_are_derived_from_ids();
void test_caption_paths_are_derived_from_ids();
void test_thumbnail_file_names_map_to_ids();

void test_image_id_validation_covers_boundaries_and_invalid_characters()
{
    TEST_ASSERT_TRUE(memento::is_valid_image_id("a"));
    TEST_ASSERT_TRUE(memento::is_valid_image_id("az09"));
    TEST_ASSERT_FALSE(memento::is_valid_image_id("Upper"));
    TEST_ASSERT_FALSE(memento::is_valid_image_id("dash-name"));
    TEST_ASSERT_FALSE(memento::is_valid_image_id("under_score"));
    TEST_ASSERT_FALSE(memento::is_valid_image_id(""));
    TEST_ASSERT_FALSE(memento::is_valid_image_id("bad/name"));
    TEST_ASSERT_FALSE(memento::is_valid_image_id("white space"));
    TEST_ASSERT_FALSE(memento::is_valid_image_id("dot.dot"));

    const std::string maximum_id(memento::max_image_id_length, 'a');
    const std::string too_long_id(memento::max_image_id_length + 1, 'a');

    TEST_ASSERT_TRUE(
        memento::is_valid_image_id(etl::string_view(maximum_id.data(), maximum_id.size())));

    TEST_ASSERT_FALSE(
        memento::is_valid_image_id(etl::string_view(too_long_id.data(), too_long_id.size())));
}

void test_image_paths_are_derived_from_ids()
{
    const auto display_path = memento::display_image_path("abc01");

    TEST_ASSERT_EQUAL_STRING("/memento/images/abc01.bmp", display_path.c_str());
    TEST_ASSERT_EQUAL_STRING(
        "/memento/images/abc01.tmp",
        memento::upload_temp_path("abc01").c_str());

    const std::string maximum_id(memento::max_image_id_length, 'a');

    TEST_ASSERT_LESS_OR_EQUAL(
        memento::max_image_path_length,
        memento::display_image_path(etl::string_view(maximum_id.data(), maximum_id.size())).size());
}

void test_display_file_names_map_to_ids()
{
    const auto id = memento::image_id_from_display_file_name("holiday01.bmp");
    TEST_ASSERT_TRUE(id.has_value());
    TEST_ASSERT_EQUAL_STRING("holiday01", id->c_str());

    TEST_ASSERT_FALSE(memento::image_id_from_display_file_name("holiday01.BMP").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_display_file_name("holiday01.raw").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_display_file_name(".bmp").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_display_file_name("._holiday01.bmp").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_display_file_name("bad name.bmp").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_display_file_name("").has_value());

    const std::string maximum_name = std::string(memento::max_image_id_length, 'a') + ".bmp";
    const std::string too_long_name = std::string(memento::max_image_id_length + 1, 'a') + ".bmp";

    TEST_ASSERT_TRUE(
        memento::image_id_from_display_file_name(
            etl::string_view(maximum_name.data(), maximum_name.size()))
            .has_value());

    TEST_ASSERT_FALSE(
        memento::image_id_from_display_file_name(
            etl::string_view(too_long_name.data(), too_long_name.size()))
            .has_value());
}

void test_upload_temp_file_names_map_to_ids()
{
    const auto id = memento::image_id_from_upload_temp_file_name("holiday01.tmp");
    TEST_ASSERT_TRUE(id.has_value());
    TEST_ASSERT_EQUAL_STRING("holiday01", id->c_str());

    TEST_ASSERT_FALSE(memento::image_id_from_upload_temp_file_name("holiday01.bmp").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_upload_temp_file_name("holiday01.TMP").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_upload_temp_file_name("._holiday01.tmp").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_upload_temp_file_name(".tmp").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_display_file_name("holiday01.tmp").has_value());
}

void test_thumbnail_paths_are_derived_from_ids()
{
    TEST_ASSERT_EQUAL_STRING("/memento/thumbs/abc01.jpg", memento::thumbnail_path("abc01").c_str());
    TEST_ASSERT_EQUAL_STRING("/memento/thumbs/abc01.png", memento::preview_path("abc01").c_str());
    TEST_ASSERT_EQUAL_STRING(
        "/memento/thumbs/abc01.tmp",
        memento::thumbnail_temp_path("abc01").c_str());
}

void test_caption_paths_are_derived_from_ids()
{
    TEST_ASSERT_EQUAL_STRING("/memento/captions/abc01.txt", memento::caption_path("abc01").c_str());
    TEST_ASSERT_EQUAL_STRING(
        "/memento/captions/abc01.tmp",
        memento::caption_temp_path("abc01").c_str());
}

void test_thumbnail_file_names_map_to_ids()
{
    const auto id = memento::image_id_from_thumbnail_file_name("holiday01.jpg");
    TEST_ASSERT_TRUE(id.has_value());
    TEST_ASSERT_EQUAL_STRING("holiday01", id->c_str());

    TEST_ASSERT_FALSE(memento::image_id_from_thumbnail_file_name("holiday01.JPG").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_thumbnail_file_name("holiday01.bmp").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_thumbnail_file_name("../holiday01.jpg").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_thumbnail_file_name(".jpg").has_value());
    TEST_ASSERT_FALSE(memento::image_id_from_thumbnail_file_name("").has_value());
}

void run_image_entry_tests()
{
    RUN_TEST(test_image_id_validation_covers_boundaries_and_invalid_characters);
    RUN_TEST(test_image_paths_are_derived_from_ids);
    RUN_TEST(test_display_file_names_map_to_ids);
    RUN_TEST(test_upload_temp_file_names_map_to_ids);
    RUN_TEST(test_thumbnail_paths_are_derived_from_ids);
    RUN_TEST(test_caption_paths_are_derived_from_ids);
    RUN_TEST(test_thumbnail_file_names_map_to_ids);
}
