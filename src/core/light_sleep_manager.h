/**
 * @file light_sleep_manager.h
 * @brief Manager per Light Sleep ottimizzato per chiave OFF
 * @author Claude AI Assistant
 * @date 2024
 */

#ifndef LIGHT_SLEEP_MANAGER_H
#define LIGHT_SLEEP_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/gpio.h>
#include <driver/ledc.h>

// Include condizionale per power management
#ifdef CONFIG_PM_ENABLE
#include <esp_pm.h>
#endif

class LightSleepManager {
public:
    static bool enableLightSleep();
    static bool disableLightSleep();
    static bool isLightSleepActive();
    
private:
    static bool suspendNonCriticalTasks();
    static bool resumeNonCriticalTasks();
    static bool disableHardwareTimers();
    static bool enableHardwareTimers();
    static bool configureGPIOForLowPower();
    static bool shutdownWiFiCompletely();
    static bool restoreWiFi();
    
    static bool light_sleep_enabled;
    static bool tasks_suspended;
    static bool timers_disabled; 
    static bool wifi_was_disabled;
};

#endif // LIGHT_SLEEP_MANAGER_H