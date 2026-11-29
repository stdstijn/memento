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
void run_image_store_tests();
void run_collection_state_tests();
void run_display_bmp_tests();
void run_thumbnail_tests();
void run_wake_policy_tests();
void run_state_sequence_tests();
void run_portal_session_tests();
void run_wifi_credentials_tests();
void run_error_policy_tests();
void run_json_text_tests();
void run_epoch_text_tests();
void run_interval_text_tests();
void run_caption_text_tests();
void run_quiet_hours_tests();
void run_quiet_text_tests();
void run_led_pattern_tests();
void run_battery_curve_tests();

int main()
{
    UNITY_BEGIN();
    run_state_codec_tests();
    run_shuffle_bag_tests();
    run_image_entry_tests();
    run_image_collection_tests();
    run_image_store_tests();
    run_collection_state_tests();
    run_display_bmp_tests();
    run_thumbnail_tests();
    run_wake_policy_tests();
    run_state_sequence_tests();
    run_portal_session_tests();
    run_wifi_credentials_tests();
    run_error_policy_tests();
    run_json_text_tests();
    run_epoch_text_tests();
    run_interval_text_tests();
    run_caption_text_tests();
    run_quiet_hours_tests();
    run_quiet_text_tests();
    run_led_pattern_tests();
    run_battery_curve_tests();
    return UNITY_END();
}
