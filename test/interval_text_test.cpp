#include "interval_text.hpp"

#include <unity.h>

#include <cstdint>

using memento::parse_interval_seconds;
using memento::portal_interval_seconds;

void test_interval_text_reads_every_offered_interval();
void test_interval_text_rejects_text_that_is_not_plain_digits();
void test_interval_text_rejects_intervals_not_offered();

void test_interval_text_reads_every_offered_interval()
{
    TEST_ASSERT_EQUAL_UINT32(10800U, parse_interval_seconds("10800").value_or(0));
    TEST_ASSERT_EQUAL_UINT32(21600U, parse_interval_seconds("21600").value_or(0));
    TEST_ASSERT_EQUAL_UINT32(43200U, parse_interval_seconds("43200").value_or(0));
    TEST_ASSERT_EQUAL_UINT32(86400U, parse_interval_seconds("86400").value_or(0));
    TEST_ASSERT_EQUAL_size_t(4, portal_interval_seconds.size());
}

void test_interval_text_rejects_text_that_is_not_plain_digits()
{
    TEST_ASSERT_FALSE(parse_interval_seconds("").has_value());
    TEST_ASSERT_FALSE(parse_interval_seconds("+21600").has_value());
    TEST_ASSERT_FALSE(parse_interval_seconds("-21600").has_value());
    TEST_ASSERT_FALSE(parse_interval_seconds(" 21600").has_value());
    TEST_ASSERT_FALSE(parse_interval_seconds("21600\n").has_value());
    TEST_ASSERT_FALSE(parse_interval_seconds("21600.0").has_value());
    TEST_ASSERT_FALSE(parse_interval_seconds("6h").has_value());
}

void test_interval_text_rejects_intervals_not_offered()
{
    TEST_ASSERT_FALSE(parse_interval_seconds("0").has_value());
    TEST_ASSERT_FALSE(parse_interval_seconds("60").has_value());
    TEST_ASSERT_FALSE(parse_interval_seconds("6").has_value());
    TEST_ASSERT_FALSE(parse_interval_seconds("21601").has_value());
    // A leading zero would still read as an offered value, but is longer than any of them.
    TEST_ASSERT_FALSE(parse_interval_seconds("021600").has_value());
    TEST_ASSERT_FALSE(parse_interval_seconds("4294967295").has_value());
}

void run_interval_text_tests()
{
    RUN_TEST(test_interval_text_reads_every_offered_interval);
    RUN_TEST(test_interval_text_rejects_text_that_is_not_plain_digits);
    RUN_TEST(test_interval_text_rejects_intervals_not_offered);
}
