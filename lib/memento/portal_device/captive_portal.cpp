#include "captive_portal.hpp"

#include <WiFi.h>

#include <cstddef>

// The page, its stylesheet and its scripts are embedded by board_build.embed_files in
// platformio.ini, so they are served from flash; the AP has no internet, so nothing may be loaded
// from outside.
extern const char portal_html_start[] asm("_binary_web_portal_html_start");
extern const char portal_html_end[] asm("_binary_web_portal_html_end");
extern const char portal_css_start[] asm("_binary_web_portal_css_start");
extern const char portal_css_end[] asm("_binary_web_portal_css_end");
extern const char portal_js_start[] asm("_binary_web_portal_js_start");
extern const char portal_js_end[] asm("_binary_web_portal_js_end");
extern const char convert_js_start[] asm("_binary_web_convert_js_start");
extern const char convert_js_end[] asm("_binary_web_convert_js_end");
extern const char editor_js_start[] asm("_binary_web_editor_js_start");
extern const char editor_js_end[] asm("_binary_web_editor_js_end");
extern const char local_time_js_start[] asm("_binary_web_local_time_js_start");
extern const char local_time_js_end[] asm("_binary_web_local_time_js_end");

namespace memento
{

namespace
{

constexpr char tag[] = "Portal";

// Android skips its captive-portal probe at a private address such as the default 192.168.4.1, so
// it would never offer the sign-in pop-up.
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

constexpr char cache_control_header[] = "Cache-Control";
constexpr char no_store[] = "no-store";

// send_P sends straight from flash; send() would copy the file into a heap String first. Embedded
// binary files have no terminator, so the length comes from the end symbol.
void send_embedded(WebServer& server, const char* content_type, const char* start, const char* end)
{
    // A cached page or script from an older firmware would not match the current routes.
    server.sendHeader(cache_control_header, no_store);
    server.send_P(http_ok, content_type, start, static_cast<std::size_t>(end - start));
}

} // namespace

CaptivePortal::CaptivePortal()
    : server(http_port),
      network()
{
}

bool CaptivePortal::start(const char* ssid, const char* password)
{
    network.assign(ssid);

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

    on("/", HTTP_GET, [this]() { serve_page(); });
    on("/portal.css", HTTP_GET, [this]() { serve_stylesheet(); });
    on("/portal.js", HTTP_GET, [this]() { serve_script(); });
    on("/convert.js", HTTP_GET, [this]() { serve_converter(); });
    on("/editor.js", HTTP_GET, [this]() { serve_editor(); });
    on("/local_time.js", HTTP_GET, [this]() { serve_local_time(); });

    server.onNotFound([this]() { redirect_to_page(); });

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

void CaptivePortal::on(const Uri& uri, HTTPMethod method, WebServer::THandlerFunction handler)
{
    server.on(
        uri,
        method,
        [this, handler]()
        {
            last_request_at_milliseconds = millis();
            handler();
        });
}

void CaptivePortal::on(
    const Uri& uri,
    HTTPMethod method,
    WebServer::THandlerFunction handler,
    WebServer::THandlerFunction upload_handler)
{
    server.on(
        uri,
        method,
        [this, handler]()
        {
            last_request_at_milliseconds = millis();
            handler();
        },
        [this, upload_handler]()
        {
            last_request_at_milliseconds = millis();
            upload_handler();
        });
}

WebServer& CaptivePortal::web_server()
{
    return server;
}

etl::string_view CaptivePortal::network_name() const
{
    return etl::string_view(network.data(), network.size());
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

void CaptivePortal::serve_page()
{
    send_embedded(server, "text/html", portal_html_start, portal_html_end);

    ESP_LOGI(tag, "served page");
}

void CaptivePortal::serve_stylesheet()
{
    send_embedded(server, "text/css", portal_css_start, portal_css_end);

    ESP_LOGI(tag, "served stylesheet");
}

void CaptivePortal::serve_script()
{
    send_embedded(server, "text/javascript", portal_js_start, portal_js_end);

    ESP_LOGI(tag, "served script");
}

void CaptivePortal::serve_converter()
{
    send_embedded(server, "text/javascript", convert_js_start, convert_js_end);

    ESP_LOGI(tag, "served converter");
}

void CaptivePortal::serve_editor()
{
    send_embedded(server, "text/javascript", editor_js_start, editor_js_end);

    ESP_LOGI(tag, "served editor");
}

void CaptivePortal::serve_local_time()
{
    send_embedded(server, "text/javascript", local_time_js_start, local_time_js_end);

    ESP_LOGI(tag, "served local time");
}

void CaptivePortal::redirect_to_page()
{
    last_request_at_milliseconds = millis();

    server.sendHeader("Location", portal_url);
    server.send(http_found, "text/plain", portal_url);

    ESP_LOGI(tag, "redirected %s%s", server.hostHeader().c_str(), server.uri().c_str());
}

} // namespace memento
