#include "rtc_manager.hpp"

#include <Arduino.h>
#include <Inkplate.h>

namespace memento
{

namespace
{

constexpr char tag[] = "RTC";

} // namespace

RTCManager::RTCManager(Inkplate& inkplate)
    : inkplate(inkplate)
{
}

bool RTCManager::is_set() const
{
    return inkplate.rtc.isSet();
}

std::uint32_t RTCManager::get_epoch() const
{
    if (!is_set())
    {
        ESP_LOGE(tag, "clock unset; cannot read epoch");
        return 0;
    }

    return inkplate.rtc.getEpoch();
}

void RTCManager::set_epoch(std::uint32_t epoch)
{
    inkplate.rtc.setEpoch(epoch);
    ESP_LOGI(tag, "RTC epoch set to %u", epoch);
}

bool RTCManager::set_alarm_epoch(std::uint32_t epoch)
{
    if (!is_set())
    {
        ESP_LOGE(tag, "clock unset; cannot set alarm");
        return false;
    }

    const std::uint32_t current_epoch = get_epoch();
    if (epoch <= current_epoch)
    {
        ESP_LOGE(tag, "alarm epoch %u is not later than current epoch %u", epoch, current_epoch);
        return false;
    }

    inkplate.rtc.clearAlarmFlag();
    inkplate.rtc.setAlarmEpoch(epoch, RTC_ALARM_MATCH_DHHMMSS);

    ESP_LOGD(tag, "RTC alarm requested for epoch %u", epoch);

    return true;
}

void RTCManager::clear_alarm_flag()
{
    inkplate.rtc.clearAlarmFlag();
}

} // namespace memento
