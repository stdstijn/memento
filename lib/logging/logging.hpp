#pragma once

#include <ArduinoLog.h>
#include <Print.h>

#define LOGF(tag, format, ...) Log.fatalln("%s: " format, tag, ##__VA_ARGS__)
#define LOGE(tag, format, ...) Log.errorln("%s: " format, tag, ##__VA_ARGS__)
#define LOGW(tag, format, ...) Log.warningln("%s: " format, tag, ##__VA_ARGS__)
#define LOGI(tag, format, ...) Log.noticeln("%s: " format, tag, ##__VA_ARGS__)
#define LOGD(tag, format, ...) Log.traceln("%s: " format, tag, ##__VA_ARGS__)
#define LOGV(tag, format, ...) Log.verboseln("%s: " format, tag, ##__VA_ARGS__)

namespace memento
{
namespace logging
{

// Configures ArduinoLog to print ESP-IDF style lines with level colours.
void initialize(Print& output);

} // namespace logging
} // namespace memento
