#pragma once

// Stand-in for the board's Arduino.h, so portable code compiles in the native tests and logs
// nothing.

#define ESP_LOGE(tag, format, ...) ((void)0)
#define ESP_LOGW(tag, format, ...) ((void)0)
#define ESP_LOGI(tag, format, ...) ((void)0)
#define ESP_LOGD(tag, format, ...) ((void)0)
