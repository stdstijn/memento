#include "image_entry.hpp"

#include <etl/string_view.h>
#include <unity.h>

#include <cstring>
#include <string>

void test_image_id_validation_covers_boundaries_and_invalid_characters();
void test_image_paths_are_derived_from_ids();
void test_display_file_names_map_to_ids();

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
    const auto raw_path = memento::raw_image_path("abc_01");
    const auto display_path = memento::display_image_path("abc_01");
    const auto thumbnail_path = memento::thumb_image_path("abc_01");

    TEST_ASSERT_EQUAL_STRING("/memento/images/abc_01.raw", raw_path.c_str());
    TEST_ASSERT_EQUAL_STRING("/memento/images/abc_01.bmp", display_path.c_str());
    TEST_ASSERT_EQUAL_STRING("/memento/thumbs/abc_01.thumb", thumbnail_path.c_str());

    const std::string maximum_id(memento::max_image_id_length, 'a');
    const auto maximum_path =
        memento::raw_image_path(etl::string_view(maximum_id.data(), maximum_id.size()));
    const auto maximum_thumbnail_path =
        memento::thumb_image_path(etl::string_view(maximum_id.data(), maximum_id.size()));

    TEST_ASSERT_LESS_OR_EQUAL(memento::max_image_path_length, maximum_path.size());
    TEST_ASSERT_LESS_OR_EQUAL(
        memento::max_image_path_length,
        memento::display_image_path(etl::string_view(maximum_id.data(), maximum_id.size())).size());
    TEST_ASSERT_LESS_OR_EQUAL(memento::max_image_path_length, maximum_thumbnail_path.size());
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

void run_image_entry_tests()
{
    RUN_TEST(test_image_id_validation_covers_boundaries_and_invalid_characters);
    RUN_TEST(test_image_paths_are_derived_from_ids);
    RUN_TEST(test_display_file_names_map_to_ids);
}
