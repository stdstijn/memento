#pragma once

#include <etl/optional.h>

#include <cstdint>

namespace memento
{

// The version and time of the last firmware installed through the portal, kept in the board's NVS
// so they survive power loss and a card swap.
class InstallRecord
{
public:
    // Saves both; logs and returns false when NVS cannot be written.
    [[nodiscard]] bool save(const char* version, std::uint32_t installed_epoch);

    // The install time in UTC seconds when the stored version is `running_version`; nullopt when
    // nothing is stored or another firmware runs now (one flashed over USB since).
    [[nodiscard]] etl::optional<std::uint32_t> installed_epoch_of(const char* running_version);
};

} // namespace memento
