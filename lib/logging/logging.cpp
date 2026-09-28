#include "logging.hpp"

#include <Arduino.h>
#include <ArduinoLog.h>

#ifndef MEMENTO_LOG_LEVEL
#define MEMENTO_LOG_LEVEL LOG_LEVEL_WARNING
#endif

#ifndef MEMENTO_LOG_COLORS
#define MEMENTO_LOG_COLORS 1
#endif

namespace memento
{
namespace logging
{

namespace
{

constexpr const char* color_reset = "\033[0m";

struct LevelStyle
{
    char letter;
    const char* color;
};

// Mirrors ESP-IDF: E red, W yellow, I green, D/V uncoloured. Fatal has no IDF equivalent.
LevelStyle style_for(int level)
{
    switch (level)
    {
        case LOG_LEVEL_FATAL:
            return {'F', "\033[1;31m"};
        case LOG_LEVEL_ERROR:
            return {'E', "\033[0;31m"};
        case LOG_LEVEL_WARNING:
            return {'W', "\033[0;33m"};
        case LOG_LEVEL_INFO:
            return {'I', "\033[0;32m"};
        case LOG_LEVEL_TRACE:
            return {'D', nullptr};
        case LOG_LEVEL_VERBOSE:
        default:
            return {'V', nullptr};
    }
}

void print_prefix(Print* output, int level)
{
    const LevelStyle style = style_for(level);

    if (MEMENTO_LOG_COLORS && style.color != nullptr)
    {
        output->print(style.color);
    }

    output->printf("%c (%lu) ", style.letter, static_cast<unsigned long>(millis()));
}

void print_suffix(Print* output, int level)
{
    if (MEMENTO_LOG_COLORS && style_for(level).color != nullptr)
    {
        output->print(color_reset);
    }
}

} // namespace

void initialize(Print& output)
{
    Log.begin(MEMENTO_LOG_LEVEL, &output, false);
    Log.setPrefix(print_prefix);
    Log.setSuffix(print_suffix);
}

} // namespace logging
} // namespace memento
