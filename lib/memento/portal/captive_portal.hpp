#pragma once

#include <WebServer.h>

namespace memento
{

class CaptivePortal
{
public:
    CaptivePortal();

    // Starts the WPA2 access point and the web server; returns false when the AP did not start.
    [[nodiscard]] bool start(const char* ssid, const char* password);

    // Serves at most one pending request; call it on every session loop iteration.
    void handle();

    // Stops the web server and turns Wi-Fi off; safe to call after a failed start.
    void stop();

private:
    void serve_hello_page();

    WebServer server;
};

} // namespace memento
