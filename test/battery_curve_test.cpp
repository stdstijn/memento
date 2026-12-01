#include "battery_curve.hpp"

#include <unity.h>

namespace
{

using memento::battery_percent;

std::uint8_t percent_of(std::uint32_t millivolt)
{
    const etl::optional<std::uint8_t> percent = battery_percent(millivolt);
    TEST_ASSERT_TRUE(percent.has_value());
    return percent.value();
}

} // namespace

void test_battery_percent_is_clamped_at_both_ends()
{
    TEST_ASSERT_EQUAL_UINT8(0, percent_of(2500));
    TEST_ASSERT_EQUAL_UINT8(0, percent_of(3300));
    TEST_ASSERT_EQUAL_UINT8(100, percent_of(4200));
    TEST_ASSERT_EQUAL_UINT8(100, percent_of(4400));
}

void test_battery_percent_follows_the_curve()
{
    TEST_ASSERT_EQUAL_UINT8(15, percent_of(3710));
    TEST_ASSERT_EQUAL_UINT8(30, percent_of(3770));
    TEST_ASSERT_EQUAL_UINT8(50, percent_of(3840));
    TEST_ASSERT_EQUAL_UINT8(25, percent_of(3750)); // halfway between 3730 and 3770
}

void test_battery_percent_is_exact_at_every_curve_point()
{
    TEST_ASSERT_EQUAL_UINT8(5, percent_of(3600));
    TEST_ASSERT_EQUAL_UINT8(10, percent_of(3690));
    TEST_ASSERT_EQUAL_UINT8(20, percent_of(3730));
    TEST_ASSERT_EQUAL_UINT8(40, percent_of(3800));
    TEST_ASSERT_EQUAL_UINT8(60, percent_of(3870));
    TEST_ASSERT_EQUAL_UINT8(70, percent_of(3950));
    TEST_ASSERT_EQUAL_UINT8(80, percent_of(4020));
    TEST_ASSERT_EQUAL_UINT8(90, percent_of(4110));
}

void test_battery_percent_rounds_down_between_points()
{
    TEST_ASSERT_EQUAL_UINT8(2, percent_of(3450));  // halfway between 3300 and 3600: 2.5
    TEST_ASSERT_EQUAL_UINT8(95, percent_of(4155)); // halfway between 4110 and 4200
    TEST_ASSERT_EQUAL_UINT8(14, percent_of(3709)); // just under the 15% point
    TEST_ASSERT_EQUAL_UINT8(29, percent_of(3769)); // just under the 30% point
}

void test_battery_percent_never_falls_as_the_voltage_rises()
{
    std::uint8_t previous = 0;

    for (std::uint32_t millivolt = 3000; millivolt <= 4300; millivolt += 5)
    {
        const std::uint8_t percent = percent_of(millivolt);
        TEST_ASSERT_TRUE(percent >= previous);
        previous = percent;
    }
}

void test_battery_percent_is_empty_without_a_battery()
{
    TEST_ASSERT_FALSE(battery_percent(0).has_value());
    TEST_ASSERT_FALSE(battery_percent(2499).has_value());
}

void run_battery_curve_tests()
{
    RUN_TEST(test_battery_percent_is_clamped_at_both_ends);
    RUN_TEST(test_battery_percent_follows_the_curve);
    RUN_TEST(test_battery_percent_is_exact_at_every_curve_point);
    RUN_TEST(test_battery_percent_rounds_down_between_points);
    RUN_TEST(test_battery_percent_never_falls_as_the_voltage_rises);
    RUN_TEST(test_battery_percent_is_empty_without_a_battery);
}
