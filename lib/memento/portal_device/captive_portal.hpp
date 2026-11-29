#pragma once

#include "wifi_credentials.hpp"

#include <DNSServer.h>
#include <WebServer.h>
#include <etl/string.h>
#include <etl/string_view.h>

#include <cstdint>

namespace memento
{

class CaptivePortal
{
public:
    CaptivePortal();

    // Starts the WPA2 access point, DNS for every name and the web server; returns false when the
    // AP or DNS did not start.
    [[nodiscard]] bool start(const char* ssid, const char* password);

    // Serves at most one pending DNS query and HTTP request; call it on every session loop
    // iteration.
    void handle();

    // Registers a route whose requests count as activity for the idle exit.
    void on(const Uri& uri, HTTPMethod method, WebServer::THandlerFunction handler);

    // Like on(), with an upload callback that runs for every multipart chunk. Each chunk counts as
    // activity too, because the session loop does not run while an upload is being received.
    void on(
        const Uri& uri,
        HTTPMethod method,
        WebServer::THandlerFunction handler,
        WebServer::THandlerFunction upload_handler);

    // For route handlers to read the request and send the reply.
    [[nodiscard]] WebServer& web_server();

    // The network name the access point was started with, for the page's details.
    [[nodiscard]] etl::string_view network_name() const;

    // The `millis()` of the last HTTP request, or of the start when none arrived yet.
    [[nodiscard]] std::uint32_t last_request_milliseconds() const;

    // Stops the web server and turns Wi-Fi off; safe to call after a failed start.
    void stop();

private:
    void serve_page();
    void serve_stylesheet();
    void serve_script();
    void serve_converter();
    void serve_editor();
    void serve_local_time();

    // Captive-portal probes ask for other names and paths; sending them to the page lets the phone
    // offer a sign-in pop-up.
    void redirect_to_page();

    DNSServer dns_server;
    WebServer server;
    etl::string<wifi_ssid_max_length> network;

    std::uint32_t last_request_at_milliseconds = 0;
};

} // namespace memento
