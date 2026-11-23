#include "state_sequence.hpp"

#include <unity.h>

void test_state_sequence_comparison_handles_wrap()
{
    TEST_ASSERT_TRUE(memento::sequence_is_newer(1, 0));
    TEST_ASSERT_TRUE(memento::sequence_is_newer(0, 0xFFFFFFFFU));
    TEST_ASSERT_FALSE(memento::sequence_is_newer(0xFFFFFFFFU, 0));
    TEST_ASSERT_FALSE(memento::sequence_is_newer(5, 5));
    TEST_ASSERT_FALSE(memento::sequence_is_newer(0x80000000U, 0));
}

void run_state_sequence_tests()
{
    RUN_TEST(test_state_sequence_comparison_handles_wrap);
}
