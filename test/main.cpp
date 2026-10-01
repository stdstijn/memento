#include <unity.h>

void setUp(void)
{
}

void tearDown(void)
{
}

void run_state_codec_tests();
void run_shuffle_bag_tests();
void run_image_entry_tests();
void run_image_manifest_tests();

int main()
{
    UNITY_BEGIN();
    run_state_codec_tests();
    run_shuffle_bag_tests();
    run_image_entry_tests();
    run_image_manifest_tests();
    return UNITY_END();
}
