#include "captive_portal.hpp"

#include <WiFi.h>

namespace memento
{

namespace
{

constexpr char tag[] = "Portal";

} // namespace

CaptivePortal::CaptivePortal() = default;

bool CaptivePortal::start(const char* ssid, const char* password)
{
    if (!WiFi.softAP(ssid, password))
    {
        ESP_LOGE(tag, "AP %s failed to start", ssid);
        return false;
    }

    ESP_LOGI(tag, "AP %s started at %s", ssid, WiFi.softAPIP().toString().c_str());

    return true;
}

void CaptivePortal::stop()
{
    // The result is not checked: arduino-esp32 2.0.17 compares a bool with ESP_OK here, so it
    // reports false even when the AP was turned off. WIFI_OFF below confirms the outcome.
    WiFi.softAPdisconnect(true);

    if (!WiFi.mode(WIFI_OFF))
    {
        ESP_LOGE(tag, "Wi-Fi could not be turned off");
        return;
    }

    ESP_LOGI(tag, "Wi-Fi off");
}

} // namespace memento
