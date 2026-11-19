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
void run_image_collection_tests();
void run_photo_cycle_tests();
void run_application_wake_policy_tests();
void run_state_sequence_tests();
void run_portal_session_tests();

int main()
{
    UNITY_BEGIN();
    run_state_codec_tests();
    run_shuffle_bag_tests();
    run_image_entry_tests();
    run_image_collection_tests();
    run_photo_cycle_tests();
    run_application_wake_policy_tests();
    run_state_sequence_tests();
    run_portal_session_tests();
    return UNITY_END();
}
