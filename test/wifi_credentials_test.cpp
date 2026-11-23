#include "wifi_credentials.hpp"

#include <etl/string.h>
#include <unity.h>

#include <cstddef>

namespace
{

constexpr std::size_t file_capacity = 160;
using FileText = etl::string<file_capacity>;

constexpr etl::string_view valid_password{"memoment"};

FileText make_file(std::size_t ssid_length, std::size_t password_length)
{
    FileText text(ssid_length, 's');
    text.append(1, '\n');
    text.append(password_length, 'p');
    text.append(1, '\n');
    return text;
}

bool is_valid(etl::string_view text)
{
    return memento::parse_wifi_credentials(text).has_value();
}

} // namespace

void test_wifi_credentials_reads_lf_and_crlf_files()
{
    const auto lf = memento::parse_wifi_credentials("Home\nsecret123\n");
    const auto crlf = memento::parse_wifi_credentials("Home\r\nsecret123\r\n");

    TEST_ASSERT_TRUE(lf.has_value());
    TEST_ASSERT_EQUAL_STRING("Home", lf->ssid.c_str());
    TEST_ASSERT_EQUAL_STRING("secret123", lf->password.c_str());
    TEST_ASSERT_TRUE(crlf.has_value());
    TEST_ASSERT_EQUAL_STRING("Home", crlf->ssid.c_str());
    TEST_ASSERT_EQUAL_STRING("secret123", crlf->password.c_str());
}

void test_wifi_credentials_accepts_missing_final_newline_and_trailing_empty_lines()
{
    const auto no_newline = memento::parse_wifi_credentials("Home\nsecret123");

    TEST_ASSERT_TRUE(no_newline.has_value());
    TEST_ASSERT_EQUAL_STRING("secret123", no_newline->password.c_str());
    TEST_ASSERT_TRUE(is_valid("Home\nsecret123\n\n\r\n"));
}

void test_wifi_credentials_keeps_spaces_and_skips_byte_order_mark()
{
    const auto spaced = memento::parse_wifi_credentials(" My Home \n pass word \n");
    const auto marked = memento::parse_wifi_credentials("\xEF\xBB\xBFHome\nsecret123\n");

    TEST_ASSERT_TRUE(spaced.has_value());
    TEST_ASSERT_EQUAL_STRING(" My Home ", spaced->ssid.c_str());
    TEST_ASSERT_EQUAL_STRING(" pass word ", spaced->password.c_str());
    TEST_ASSERT_TRUE(marked.has_value());
    TEST_ASSERT_EQUAL_STRING("Home", marked->ssid.c_str());
}

void test_wifi_credentials_checks_ssid_length()
{
    TEST_ASSERT_TRUE(is_valid(make_file(1, valid_password.size())));
    TEST_ASSERT_TRUE(is_valid(make_file(memento::wifi_ssid_max_length, valid_password.size())));
    TEST_ASSERT_FALSE(
        is_valid(make_file(memento::wifi_ssid_max_length + 1, valid_password.size())));
}

void test_wifi_credentials_checks_password_length()
{
    TEST_ASSERT_FALSE(is_valid(make_file(4, memento::wifi_password_min_length - 1)));
    TEST_ASSERT_TRUE(is_valid(make_file(4, memento::wifi_password_min_length)));
    TEST_ASSERT_TRUE(is_valid(make_file(4, memento::wifi_password_max_length)));
    TEST_ASSERT_FALSE(is_valid(make_file(4, memento::wifi_password_max_length + 1)));
}

void test_wifi_credentials_rejects_incomplete_or_extra_lines()
{
    TEST_ASSERT_FALSE(is_valid(""));
    TEST_ASSERT_FALSE(is_valid("Home\n"));
    TEST_ASSERT_FALSE(is_valid("\nsecret123\n"));
    TEST_ASSERT_FALSE(is_valid("Home\nsecret123\nextra\n"));
    TEST_ASSERT_FALSE(is_valid("Home\nsecret123\n\nextra"));
}

void test_wifi_credentials_checks_characters()
{
    const auto utf8_ssid = memento::parse_wifi_credentials("Caf\xC3\xA9\nsecret123\n");

    TEST_ASSERT_TRUE(utf8_ssid.has_value());
    TEST_ASSERT_EQUAL_STRING("Caf\xC3\xA9", utf8_ssid->ssid.c_str());
    TEST_ASSERT_FALSE(is_valid("Home\nsecr\xC3\xA9t123\n"));
    TEST_ASSERT_FALSE(is_valid("Home\nsecret\t123\n"));
    TEST_ASSERT_FALSE(is_valid("Ho\rme\nsecret123\n"));
}

void run_wifi_credentials_tests()
{
    RUN_TEST(test_wifi_credentials_reads_lf_and_crlf_files);
    RUN_TEST(test_wifi_credentials_accepts_missing_final_newline_and_trailing_empty_lines);
    RUN_TEST(test_wifi_credentials_keeps_spaces_and_skips_byte_order_mark);
    RUN_TEST(test_wifi_credentials_checks_ssid_length);
    RUN_TEST(test_wifi_credentials_checks_password_length);
    RUN_TEST(test_wifi_credentials_rejects_incomplete_or_extra_lines);
    RUN_TEST(test_wifi_credentials_checks_characters);
}
