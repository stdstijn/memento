#include "build_info.hpp"

#if !defined(MEMENTO_BUILD_VERSION) || !defined(MEMENTO_BUILD_TIME) || !defined(MEMENTO_BUILD_HOST)
#error "build_info.py (a PlatformIO extra script) defines the build information"
#endif

namespace memento
{

BuildInfo build_info()
{
    return BuildInfo{
        .version = MEMENTO_BUILD_VERSION,
        .build_time = MEMENTO_BUILD_TIME,
        .build_host = MEMENTO_BUILD_HOST,
    };
}

} // namespace memento
