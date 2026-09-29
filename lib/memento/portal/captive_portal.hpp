#pragma once

#include <cstdint>

namespace memento
{

class CaptivePortal
{
public:
    CaptivePortal();

    // Start the portal (WiFi AP + webserver)
    void start();

    // Stop the portal and tear down WiFi/webserver
    void stop();

    // Check if portal is inactive (no requests for timeout_ms)
    [[nodiscard]] bool is_inactive(std::uint32_t timeout_ms) const;

    // Check if hard deadline has been exceeded
    [[nodiscard]] bool is_past_hard_deadline() const;

private:
    // TODO: AsyncWebServer, DNSServer
    // TODO: Activity tracking and timeout management
};

} // namespace memento
