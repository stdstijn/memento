#include "rtc_manager.hpp"

#include <Arduino.h>
#include <Inkplate.h>
#include <Wire.h>

namespace memento
{

namespace
{

constexpr char tag[] = "RTC";

// PCF85063A seconds register; bit 7 (OS) is set when the oscillator stopped, for example on a
// low supply, and cleared when the time is written. The Inkplate library masks it out.
constexpr std::uint8_t seconds_register = 0x04;
constexpr std::uint8_t oscillator_stopped_bit = 0x80;
constexpr std::uint8_t pcf85063a_address = 0x51;

} // namespace

RTCManager::RTCManager(Inkplate& inkplate)
    : inkplate(inkplate)
{
}

bool RTCManager::is_set() const
{
    if (!inkplate.rtc.isSet())
    {
        return false;
    }

    if (oscillator_stopped())
    {
        ESP_LOGW(tag, "oscillator stopped since the clock was set; time is unreliable");
        return false;
    }

    return true;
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

bool RTCManager::oscillator_stopped() const
{
    i2cStart();
    Wire.beginTransmission(pcf85063a_address);
    Wire.write(seconds_register);
    Wire.endTransmission();
    const std::uint8_t received = Wire.requestFrom(pcf85063a_address, std::uint8_t{1});
    const int seconds = Wire.read();
    i2cEnd();

    if (received != 1 || seconds < 0)
    {
        ESP_LOGE(tag, "seconds register unreadable; treating the clock as stopped");
        return true;
    }

    return (static_cast<std::uint8_t>(seconds) & oscillator_stopped_bit) != 0;
}

} // namespace memento
