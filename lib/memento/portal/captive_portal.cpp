#include "captive_portal.hpp"

#include <WiFi.h>
#include <esp_heap_caps.h>

#include <cstddef>
#include <cstdio>

namespace memento
{

namespace
{

constexpr char tag[] = "Portal";

// Android only probes for a captive portal at a public-looking address; at the default private
// 192.168.4.1 the owner's phone sent no probe and showed no sign-in pop-up (tested 2026-11-19).
const IPAddress access_point_address(4, 3, 2, 1);
const IPAddress access_point_subnet(255, 255, 255, 0);

// DNS answers every name with the AP address; home.arpa is reserved for home networks (RFC 8375)
// and is not forced to HTTPS by browsers.
constexpr char portal_url[] = "http://memento.home.arpa/";

constexpr std::uint16_t dns_port = 53;
constexpr char dns_every_name[] = "*";

constexpr int http_port = 80;
constexpr int http_ok = 200;
constexpr int http_found = 302;
constexpr int http_internal_error = 500;

constexpr std::size_t hello_page_capacity = 256;

} // namespace

CaptivePortal::CaptivePortal()
    : server(http_port)
{
}

bool CaptivePortal::start(const char* ssid, const char* password)
{
    if (!WiFi.softAPConfig(access_point_address, access_point_address, access_point_subnet))
    {
        ESP_LOGE(tag, "AP address %s could not be set", access_point_address.toString().c_str());
        return false;
    }

    if (!WiFi.softAP(ssid, password))
    {
        ESP_LOGE(tag, "AP %s failed to start", ssid);
        return false;
    }

    ESP_LOGI(tag, "AP %s started at %s (%s)", ssid, WiFi.softAPIP().toString().c_str(), portal_url);

    if (!dns_server.start(dns_port, dns_every_name, WiFi.softAPIP()))
    {
        ESP_LOGE(tag, "DNS server failed to start on port %u", dns_port);
        return false;
    }

    server.on("/", HTTP_GET, [this]() { serve_hello_page(); });
    server.onNotFound([this]() { redirect_to_hello_page(); });
    // begin() reports nothing; it only fails without sockets or memory. A server that is not
    // listening gets no requests, so the session timeouts still end it and the device sleeps.
    server.begin();

    ESP_LOGI(tag, "web server started on port %d", http_port);

    last_request_at_milliseconds = millis();

    return true;
}

void CaptivePortal::handle()
{
    dns_server.processNextRequest();
    server.handleClient();
}

std::uint32_t CaptivePortal::last_request_milliseconds() const
{
    return last_request_at_milliseconds;
}

void CaptivePortal::stop()
{
    server.stop();
    dns_server.stop();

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

void CaptivePortal::serve_hello_page()
{
    last_request_at_milliseconds = millis();

    char page[hello_page_capacity];

    const int length = std::snprintf(
        page,
        sizeof(page),
        "<!DOCTYPE html><html><head><meta name=\"viewport\" content=\"width=device-width\">"
        "<title>Memento</title></head><body><h1>Memento</h1>"
        "<p>Free heap %u, largest block %u, PSRAM %u bytes.</p></body></html>",
        static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
        static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
        static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));

    if (length < 0 || static_cast<std::size_t>(length) >= sizeof(page))
    {
        ESP_LOGE(tag, "hello page does not fit %u bytes", static_cast<unsigned>(sizeof(page)));
        server.send(http_internal_error, "text/plain", "page too large");
        return;
    }

    server.send(http_ok, "text/html", page);

    ESP_LOGI(tag, "served hello page");
}

void CaptivePortal::redirect_to_hello_page()
{
    last_request_at_milliseconds = millis();

    server.sendHeader("Location", portal_url);
    server.send(http_found, "text/plain", portal_url);

    ESP_LOGI(tag, "redirected %s%s", server.hostHeader().c_str(), server.uri().c_str());
}

} // namespace memento
