#include <memento_application.hpp>

#include <Arduino.h>
#include <etl/error_handler.h>

namespace
{

constexpr char tag[] = "Main";

constexpr unsigned long serial_baud = 115200;

memento::MementoApplication application;

void log_etl_error(const etl::exception& error)
{
    ESP_LOGE(
        "ETL",
        "%s (%s:%d)",
        error.what(),
        error.file_name(),
        static_cast<int>(error.line_number()));
}

} // namespace

// Keeps a firmware installed through the portal pending until the application confirms it before
// its first sleep, instead of the framework accepting it at start. C linkage: the framework's weak
// default is C.
extern "C" bool verifyRollbackLater()
{
    return true;
}

void setup()
{
    Serial.begin(serial_baud);

    etl::error_handler::set_callback<log_etl_error>();

    ESP_LOGI(tag, "Memento starting");

    application.setup();
}

void loop()
{
    // After run(), device enters deep sleep and never returns here
    application.run();
}
