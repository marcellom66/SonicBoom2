/**
 * @file simple_light_sleep.h
 * @brief Light Sleep semplificato compatibile con tutti i chip ESP32
 * @author Claude AI Assistant
 * @date 2024
 */

#ifndef SIMPLE_LIGHT_SLEEP_H
#define SIMPLE_LIGHT_SLEEP_H

#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>

class SimpleLightSleep {
public:
    static bool enableLightSleep();
    static bool disableLightSleep();
    static bool isLightSleepActive();
    
private:
    static bool shutdownWiFiCompletely();
    static bool restoreWiFi();
    
    static bool light_sleep_enabled;
    static bool wifi_was_disabled;
};

#endif // SIMPLE_LIGHT_SLEEP_H