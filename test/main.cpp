#include <unity.h>

#include <etl/error_handler.h>

#include <cstddef>
#include <cstdio>

namespace
{

constexpr std::size_t etl_error_message_size = 160;

// A failed ETL check (overflow, bad index) would otherwise pass silently; it fails the running test.
void fail_on_etl_error(const etl::exception& error)
{
    static char message[etl_error_message_size];

    std::snprintf(
        message,
        sizeof(message),
        "ETL error: %s (%s:%d)",
        error.what(),
        error.file_name(),
        static_cast<int>(error.line_number()));

    TEST_FAIL_MESSAGE(message);
}

} // namespace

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
void run_battery_curve_tests();

int main()
{
    etl::error_handler::set_callback<fail_on_etl_error>();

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
    run_battery_curve_tests();
    return UNITY_END();
}
