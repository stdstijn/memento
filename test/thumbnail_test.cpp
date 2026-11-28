#include "thumbnail.hpp"

#include <etl/array.h>
#include <unity.h>

namespace
{

constexpr etl::array<std::uint8_t, memento::jpeg_start_marker_size> valid_start{0xFF, 0xD8, 0xFF};
constexpr etl::array<std::uint8_t, memento::jpeg_end_marker_size> valid_end{0xFF, 0xD9};

constexpr std::uint64_t typical_thumbnail_size = 5 * 1024;

using memento::is_valid_thumbnail;

} // namespace

void test_thumbnail_accepts_jpeg_markers_within_size_limit();
void test_thumbnail_rejects_wrong_markers();
void test_thumbnail_rejects_out_of_range_sizes();

void test_thumbnail_accepts_jpeg_markers_within_size_limit()
{
    TEST_ASSERT_TRUE(is_valid_thumbnail(valid_start, valid_end, typical_thumbnail_size));
    TEST_ASSERT_TRUE(is_valid_thumbnail(valid_start, valid_end, memento::max_thumbnail_size));
    TEST_ASSERT_TRUE(is_valid_thumbnail(
        valid_start,
        valid_end,
        memento::jpeg_start_marker_size + memento::jpeg_end_marker_size));
}

void test_thumbnail_rejects_wrong_markers()
{
    constexpr etl::array<std::uint8_t, 3> bmp_start{'B', 'M', 0x00};
    constexpr etl::array<std::uint8_t, 3> truncated_start_marker{0xFF, 0xD8, 0x00};
    constexpr etl::array<std::uint8_t, 2> truncated_end{0x12, 0x34};
    constexpr etl::array<std::uint8_t, 2> short_start{0xFF, 0xD8};
    constexpr etl::array<std::uint8_t, 1> short_end{0xD9};

    TEST_ASSERT_FALSE(is_valid_thumbnail(bmp_start, valid_end, typical_thumbnail_size));
    TEST_ASSERT_FALSE(
        is_valid_thumbnail(truncated_start_marker, valid_end, typical_thumbnail_size));
    TEST_ASSERT_FALSE(is_valid_thumbnail(valid_start, truncated_end, typical_thumbnail_size));
    TEST_ASSERT_FALSE(is_valid_thumbnail(short_start, valid_end, typical_thumbnail_size));
    TEST_ASSERT_FALSE(is_valid_thumbnail(valid_start, short_end, typical_thumbnail_size));
    TEST_ASSERT_FALSE(is_valid_thumbnail({}, {}, typical_thumbnail_size));
}

void test_thumbnail_rejects_out_of_range_sizes()
{
    TEST_ASSERT_FALSE(is_valid_thumbnail(valid_start, valid_end, memento::max_thumbnail_size + 1));
    TEST_ASSERT_FALSE(is_valid_thumbnail(valid_start, valid_end, 0));
    TEST_ASSERT_FALSE(is_valid_thumbnail(
        valid_start,
        valid_end,
        memento::jpeg_start_marker_size + memento::jpeg_end_marker_size - 1));
}

void run_thumbnail_tests()
{
    RUN_TEST(test_thumbnail_accepts_jpeg_markers_within_size_limit);
    RUN_TEST(test_thumbnail_rejects_wrong_markers);
    RUN_TEST(test_thumbnail_rejects_out_of_range_sizes);
}
