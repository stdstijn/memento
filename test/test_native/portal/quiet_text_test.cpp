#include "quiet_text.hpp"

#include <unity.h>

#include <etl/string.h>

using memento::parse_quiet_setting;

void test_quiet_text_reads_hours_and_rule();
void test_quiet_text_reads_off();
void test_quiet_text_rejects_bad_hours();
void test_quiet_text_rejects_bad_rules();
void test_quiet_text_rejects_bad_layout();

void test_quiet_text_reads_hours_and_rule()
{
    const auto setting = parse_quiet_setting("22 7 STD-1DST,M3.5.0,M10.5.0/3");
    TEST_ASSERT_TRUE(setting.has_value());
    TEST_ASSERT_EQUAL_UINT8(22, setting->start_hour);
    TEST_ASSERT_EQUAL_UINT8(7, setting->end_hour);
    TEST_ASSERT_EQUAL_STRING("STD-1DST,M3.5.0,M10.5.0/3", setting->time_zone_rule.c_str());

    const auto padded = parse_quiet_setting("01 05 <+0545>-5:45");
    TEST_ASSERT_TRUE(padded.has_value());
    TEST_ASSERT_EQUAL_UINT8(1, padded->start_hour);
    TEST_ASSERT_EQUAL_UINT8(5, padded->end_hour);
    TEST_ASSERT_EQUAL_STRING("<+0545>-5:45", padded->time_zone_rule.c_str());

    const auto zero_hour = parse_quiet_setting("0 23 STD0");
    TEST_ASSERT_TRUE(zero_hour.has_value());
    TEST_ASSERT_EQUAL_UINT8(0, zero_hour->start_hour);
    TEST_ASSERT_EQUAL_UINT8(23, zero_hour->end_hour);
}

void test_quiet_text_reads_off()
{
    const auto setting = parse_quiet_setting("off");
    TEST_ASSERT_TRUE(setting.has_value());
    TEST_ASSERT_EQUAL_UINT8(setting->start_hour, setting->end_hour);
    TEST_ASSERT_TRUE(setting->time_zone_rule.empty());
}

void test_quiet_text_rejects_bad_hours()
{
    TEST_ASSERT_FALSE(parse_quiet_setting("24 7 STD0").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("22 24 STD0").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("7 7 STD0").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("022 7 STD0").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("-1 7 STD0").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("+2 7 STD0").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting(" 7 STD0").has_value());
}

void test_quiet_text_rejects_bad_rules()
{
    TEST_ASSERT_FALSE(parse_quiet_setting("22 7 ").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("22 7 STD 0").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("22 7 STD\"0").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("22 7 STD\\0").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("22 7 STD0\n").has_value());

    etl::string<64> longest = "22 7 ";
    for (std::size_t index = 0; index < memento::max_time_zone_rule_length; ++index)
    {
        longest.push_back('A');
    }
    TEST_ASSERT_TRUE(
        parse_quiet_setting(etl::string_view(longest.data(), longest.size())).has_value());

    longest.push_back('A');
    TEST_ASSERT_FALSE(
        parse_quiet_setting(etl::string_view(longest.data(), longest.size())).has_value());
}

void test_quiet_text_rejects_bad_layout()
{
    TEST_ASSERT_FALSE(parse_quiet_setting("").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("Off").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("off ").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("22").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("22 7").has_value());
    TEST_ASSERT_FALSE(parse_quiet_setting("22  7 STD0").has_value());
}

void run_quiet_text_tests()
{
    RUN_TEST(test_quiet_text_reads_hours_and_rule);
    RUN_TEST(test_quiet_text_reads_off);
    RUN_TEST(test_quiet_text_rejects_bad_hours);
    RUN_TEST(test_quiet_text_rejects_bad_rules);
    RUN_TEST(test_quiet_text_rejects_bad_layout);
}
