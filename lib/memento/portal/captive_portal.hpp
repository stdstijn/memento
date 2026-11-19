#pragma once

namespace memento
{

class CaptivePortal
{
public:
    CaptivePortal();

    // Starts the WPA2 access point; returns false when Wi-Fi did not start.
    [[nodiscard]] bool start(const char* ssid, const char* password);

    // Turns the access point and Wi-Fi off; safe to call after a failed start.
    void stop();
};

} // namespace memento
