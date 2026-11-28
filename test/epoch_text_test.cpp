#include "epoch_text.hpp"

#include <unity.h>

#include <cstdint>

using memento::earliest_valid_epoch;
using memento::parse_epoch_seconds;

void test_epoch_text_reads_plain_seconds();
void test_epoch_text_accepts_the_range_bounds();
void test_epoch_text_rejects_text_that_is_not_plain_digits();
void test_epoch_text_rejects_times_outside_the_range();

void test_epoch_text_reads_plain_seconds()
{
    const auto epoch = parse_epoch_seconds("1795556400");
    TEST_ASSERT_TRUE(epoch.has_value());
    TEST_ASSERT_EQUAL_UINT32(1795556400U, *epoch);
}

void test_epoch_text_accepts_the_range_bounds()
{
    const auto earliest = parse_epoch_seconds("1704067200");
    TEST_ASSERT_TRUE(earliest.has_value());
    TEST_ASSERT_EQUAL_UINT32(earliest_valid_epoch, *earliest);

    const auto latest = parse_epoch_seconds("4294967295");
    TEST_ASSERT_TRUE(latest.has_value());
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, *latest);
}

void test_epoch_text_rejects_text_that_is_not_plain_digits()
{
    TEST_ASSERT_FALSE(parse_epoch_seconds("").has_value());
    TEST_ASSERT_FALSE(parse_epoch_seconds("+1795556400").has_value());
    TEST_ASSERT_FALSE(parse_epoch_seconds("-1795556400").has_value());
    TEST_ASSERT_FALSE(parse_epoch_seconds(" 1795556400").has_value());
    TEST_ASSERT_FALSE(parse_epoch_seconds("1795556400\n").has_value());
    TEST_ASSERT_FALSE(parse_epoch_seconds("1795556400.5").has_value());
    TEST_ASSERT_FALSE(parse_epoch_seconds("17955a6400").has_value());
}

void test_epoch_text_rejects_times_outside_the_range()
{
    TEST_ASSERT_FALSE(parse_epoch_seconds("1704067199").has_value());
    TEST_ASSERT_FALSE(parse_epoch_seconds("0").has_value());
    TEST_ASSERT_FALSE(parse_epoch_seconds("4294967296").has_value());
    TEST_ASSERT_FALSE(parse_epoch_seconds("99999999999").has_value());
    // Milliseconds, as JavaScript's Date.now() gives them, are far too large.
    TEST_ASSERT_FALSE(parse_epoch_seconds("1795556400000").has_value());
}

void run_epoch_text_tests()
{
    RUN_TEST(test_epoch_text_reads_plain_seconds);
    RUN_TEST(test_epoch_text_accepts_the_range_bounds);
    RUN_TEST(test_epoch_text_rejects_text_that_is_not_plain_digits);
    RUN_TEST(test_epoch_text_rejects_times_outside_the_range);
}
