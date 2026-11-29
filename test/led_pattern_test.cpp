#include "led_pattern.hpp"

#include <unity.h>

namespace
{

using memento::led_color;
using memento::LedColor;
using memento::LedPattern;

constexpr LedColor dark{0, 0, 0};

bool is_dark(LedColor color)
{
    return color == dark;
}

bool only_red(LedColor color)
{
    return color.red > 0 && color.green == 0 && color.blue == 0;
}

bool only_green(LedColor color)
{
    return color.red == 0 && color.green > 0 && color.blue == 0;
}

bool only_blue(LedColor color)
{
    return color.red == 0 && color.green == 0 && color.blue > 0;
}

} // namespace

void test_led_off_is_always_dark()
{
    TEST_ASSERT_TRUE(is_dark(led_color(LedPattern::Off, 0)));
    TEST_ASSERT_TRUE(is_dark(led_color(LedPattern::Off, 12345)));
}

void test_led_problem_blinks_red_starting_lit()
{
    TEST_ASSERT_TRUE(only_red(led_color(LedPattern::Problem, 0)));
    TEST_ASSERT_TRUE(only_red(led_color(LedPattern::Problem, 499)));
    TEST_ASSERT_TRUE(is_dark(led_color(LedPattern::Problem, 500)));
    TEST_ASSERT_TRUE(is_dark(led_color(LedPattern::Problem, 999)));
    TEST_ASSERT_TRUE(only_red(led_color(LedPattern::Problem, 1000)));
}

void test_led_portal_breathes_blue()
{
    const LedColor start = led_color(LedPattern::Portal, 0);
    const LedColor rising = led_color(LedPattern::Portal, 1000);
    const LedColor peak = led_color(LedPattern::Portal, 2000);
    const LedColor falling = led_color(LedPattern::Portal, 3000);

    TEST_ASSERT_TRUE(is_dark(start));
    TEST_ASSERT_TRUE(only_blue(rising));
    TEST_ASSERT_TRUE(only_blue(peak));
    TEST_ASSERT_TRUE(rising.blue < peak.blue);
    TEST_ASSERT_TRUE(falling == rising);
    TEST_ASSERT_TRUE(led_color(LedPattern::Portal, 4000) == start);
    TEST_ASSERT_TRUE(led_color(LedPattern::Portal, 6000) == peak);
}

void test_led_button_held_is_steady_white_then_blue()
{
    const LedColor held = led_color(LedPattern::ButtonHeld, 0);

    TEST_ASSERT_TRUE(held.red > 0);
    TEST_ASSERT_TRUE(held.red == held.green && held.green == held.blue);
    TEST_ASSERT_TRUE(led_color(LedPattern::ButtonHeld, 5000) == held);

    TEST_ASSERT_TRUE(only_blue(led_color(LedPattern::LongPressReached, 0)));
    TEST_ASSERT_TRUE(
        led_color(LedPattern::LongPressReached, 5000) ==
        led_color(LedPattern::LongPressReached, 0));
}

void test_led_short_press_fades_green_once()
{
    const LedColor start = led_color(LedPattern::ShortPress, 0);
    const LedColor middle = led_color(LedPattern::ShortPress, 500);

    TEST_ASSERT_TRUE(only_green(start));
    TEST_ASSERT_TRUE(only_green(middle));
    TEST_ASSERT_TRUE(middle.green < start.green);
    TEST_ASSERT_TRUE(is_dark(led_color(LedPattern::ShortPress, 1000)));
    TEST_ASSERT_TRUE(is_dark(led_color(LedPattern::ShortPress, 60000)));
}

void run_led_pattern_tests()
{
    RUN_TEST(test_led_off_is_always_dark);
    RUN_TEST(test_led_problem_blinks_red_starting_lit);
    RUN_TEST(test_led_portal_breathes_blue);
    RUN_TEST(test_led_button_held_is_steady_white_then_blue);
    RUN_TEST(test_led_short_press_fades_green_once);
}
