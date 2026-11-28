#include "caption_text.hpp"

#include <unity.h>

#include <etl/string.h>
#include <etl/string_view.h>

using memento::is_valid_caption;
using memento::max_caption_bytes;

void test_caption_text_accepts_plain_and_international_text();
void test_caption_text_checks_the_byte_length();
void test_caption_text_rejects_spaces_at_either_end();
void test_caption_text_rejects_control_characters_and_line_breaks();
void test_caption_text_rejects_invalid_utf8();

namespace
{

// A string_view over bytes that may include a zero byte, which a C string literal would end at.
template <std::size_t Size> etl::string_view bytes_of(const char (&text)[Size])
{
    return etl::string_view(text, Size - 1);
}

} // namespace

void test_caption_text_accepts_plain_and_international_text()
{
    TEST_ASSERT_TRUE(is_valid_caption("Texel, summer 2019"));
    TEST_ASSERT_TRUE(is_valid_caption("x"));
    // é (2 bytes), € (3 bytes), a heart with its variation selector (3 + 3) and 😀 (4 bytes).
    TEST_ASSERT_TRUE(is_valid_caption("Café à Zürich, 5 €"));
    TEST_ASSERT_TRUE(is_valid_caption("For Oma \u2764\uFE0F"));
    TEST_ASSERT_TRUE(is_valid_caption("Birthday \U0001F600"));
    TEST_ASSERT_TRUE(is_valid_caption("Spaces  inside   are fine"));
}

void test_caption_text_checks_the_byte_length()
{
    TEST_ASSERT_FALSE(is_valid_caption(""));

    etl::string<max_caption_bytes + 1> text;
    text.assign(max_caption_bytes, 'a');
    TEST_ASSERT_TRUE(is_valid_caption(text));

    text.push_back('a');
    TEST_ASSERT_FALSE(is_valid_caption(text));

    // 50 two-byte letters fill the limit; one more is past it although it is only 51 letters.
    etl::string<max_caption_bytes + 2> accented;
    for (std::size_t index = 0; index < max_caption_bytes / 2; ++index)
    {
        accented += "é";
    }
    TEST_ASSERT_TRUE(is_valid_caption(accented));
    accented += "é";
    TEST_ASSERT_FALSE(is_valid_caption(accented));
}

void test_caption_text_rejects_spaces_at_either_end()
{
    TEST_ASSERT_FALSE(is_valid_caption(" Texel"));
    TEST_ASSERT_FALSE(is_valid_caption("Texel "));
    TEST_ASSERT_FALSE(is_valid_caption(" "));
}

void test_caption_text_rejects_control_characters_and_line_breaks()
{
    TEST_ASSERT_FALSE(is_valid_caption("two\nlines"));
    TEST_ASSERT_FALSE(is_valid_caption("two\r\nlines"));
    TEST_ASSERT_FALSE(is_valid_caption("a\ttab"));
    TEST_ASSERT_FALSE(is_valid_caption(bytes_of("a\0b")));
    TEST_ASSERT_FALSE(is_valid_caption("a\x7Fz"));
    // C1 control U+0085 (next line), and the Unicode line and paragraph separators.
    TEST_ASSERT_FALSE(is_valid_caption("a\u0085b"));
    TEST_ASSERT_FALSE(is_valid_caption("a\u2028b"));
    TEST_ASSERT_FALSE(is_valid_caption("a\u2029b"));
}

void test_caption_text_rejects_invalid_utf8()
{
    // A lone continuation byte, a lead byte without its continuation, and one cut off at the end.
    TEST_ASSERT_FALSE(is_valid_caption("a\x80z"));
    TEST_ASSERT_FALSE(is_valid_caption("a\xC3z"));
    TEST_ASSERT_FALSE(is_valid_caption("caf\xC3"));
    TEST_ASSERT_FALSE(is_valid_caption("euro \xE2\x82"));
    // Overlong forms of '/' and of U+0800.
    TEST_ASSERT_FALSE(is_valid_caption("a\xC0\xAFz"));
    TEST_ASSERT_FALSE(is_valid_caption("a\xE0\x9F\xBFz"));
    // A surrogate (U+D800), a code point past U+10FFFF, and bytes that never start a sequence.
    TEST_ASSERT_FALSE(is_valid_caption("a\xED\xA0\x80z"));
    TEST_ASSERT_FALSE(is_valid_caption("a\xF4\x90\x80\x80z"));
    TEST_ASSERT_FALSE(is_valid_caption("a\xF8z"));
    TEST_ASSERT_FALSE(is_valid_caption("a\xFFz"));
}

void run_caption_text_tests()
{
    RUN_TEST(test_caption_text_accepts_plain_and_international_text);
    RUN_TEST(test_caption_text_checks_the_byte_length);
    RUN_TEST(test_caption_text_rejects_spaces_at_either_end);
    RUN_TEST(test_caption_text_rejects_control_characters_and_line_breaks);
    RUN_TEST(test_caption_text_rejects_invalid_utf8);
}
