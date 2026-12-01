#pragma once

#include "wifi_credentials.hpp"

namespace memento
{

class SDCardManager;

// The access point's name and password: those in /memento/wifi.txt when the file is valid, else
// the defaults ("Memento" and "memoment"). Logs which of the two it used.
[[nodiscard]] WifiCredentials load_wifi_credentials(SDCardManager& sd_card_manager);

} // namespace memento
