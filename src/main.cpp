#include "memento_application.hpp"

#include "button_manager.hpp"
#include "captive_portal.hpp"
#include "image_collection.hpp"
#include "image_directory.hpp"
#include "image_manager.hpp"
#include "inkplate_display.hpp"
#include "power_manager.hpp"
#include "sd_card_manager.hpp"
#include "state_store.hpp"

#include <Arduino.h>
#include <Inkplate.h>
#include <etl/error_handler.h>

namespace
{

constexpr char tag[] = "Main";

constexpr unsigned long serial_baud = 115200;

// Hardware singleton
Inkplate inkplate;

// Storage manager
memento::SDCardManager sd_card_manager(inkplate);

// Persistent state
memento::StateStore state_store(sd_card_manager);

// Managers and controllers
memento::InkplateDisplay display(inkplate);
memento::PowerManager power_manager;
memento::ButtonManager button_manager;

// Image management
memento::ImageCollection image_collection;
memento::ImageDirectory image_directory(sd_card_manager, image_collection);
memento::ImageManager image_manager(image_collection, display, sd_card_manager);

// UI/Portal
memento::CaptivePortal captive_portal;

// Application orchestrator
memento::MementoApplication application(
    display,
    sd_card_manager,
    power_manager,
    button_manager,
    state_store,
    image_directory,
    image_collection,
    image_manager,
    captive_portal);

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

void setup()
{
    Serial.begin(serial_baud);

    etl::error_handler::set_callback<log_etl_error>();

    ESP_LOGI(tag, "Memento starting");

    application.setup();
}

void loop()
{
    application.run();
    // After run(), device enters deep sleep and never returns here
}
