#include "json_text.hpp"

#include <etl/string.h>
#include <unity.h>

#include <cstddef>

namespace
{

constexpr std::size_t text_capacity = 64;
using Text = etl::string<text_capacity>;

Text as_json(etl::string_view value)
{
    Text out;
    TEST_ASSERT_TRUE(memento::append_json_string(out, value));
    return out;
}

} // namespace

void test_json_text_quotes_a_plain_name()
{
    TEST_ASSERT_EQUAL_STRING("\"Memento\"", as_json("Memento").c_str());
    TEST_ASSERT_EQUAL_STRING("\"\"", as_json("").c_str());
}

void test_json_text_escapes_quotes_and_backslashes()
{
    TEST_ASSERT_EQUAL_STRING("\"My \\\"Frame\\\" \\\\ 2\"", as_json("My \"Frame\" \\ 2").c_str());
}

void test_json_text_escapes_control_bytes()
{
    TEST_ASSERT_EQUAL_STRING("\"a\\u0009b\\u001f\"", as_json("a\tb\x1f").c_str());
}

void test_json_text_copies_utf8()
{
    TEST_ASSERT_EQUAL_STRING("\"Caf\xC3\xA9\"", as_json("Caf\xC3\xA9").c_str());
}

void test_json_text_leaves_a_too_small_buffer_unchanged()
{
    etl::string<8> out("ab");

    TEST_ASSERT_FALSE(memento::append_json_string(out, "Memento"));
    TEST_ASSERT_EQUAL_STRING("ab", out.c_str());
    TEST_ASSERT_TRUE(memento::append_json_string(out, "Mem"));
    TEST_ASSERT_EQUAL_STRING("ab\"Mem\"", out.c_str());
}

void test_json_text_worst_case_fits_its_capacity()
{
    constexpr std::size_t name_length = 4;
    etl::string<name_length * memento::json_longest_escape_length + memento::json_quotes_length>
        out;

    TEST_ASSERT_TRUE(memento::append_json_string(out, "\x01\x02\x03\x04"));
    TEST_ASSERT_EQUAL_STRING("\"\\u0001\\u0002\\u0003\\u0004\"", out.c_str());
    TEST_ASSERT_TRUE(out.full());
}

void run_json_text_tests()
{
    RUN_TEST(test_json_text_quotes_a_plain_name);
    RUN_TEST(test_json_text_escapes_quotes_and_backslashes);
    RUN_TEST(test_json_text_escapes_control_bytes);
    RUN_TEST(test_json_text_copies_utf8);
    RUN_TEST(test_json_text_leaves_a_too_small_buffer_unchanged);
    RUN_TEST(test_json_text_worst_case_fits_its_capacity);
}
