#ifndef DEBUG_CONFIG_H
#define DEBUG_CONFIG_H

// ===== CONFIGURAZIONE SISTEMA DEBUG =====
// Questo file definisce le configurazioni per il debug condizionale

// Livelli di debug
#define DEBUG_LEVEL_NONE    0
#define DEBUG_LEVEL_ERROR   1
#define DEBUG_LEVEL_WARNING 2
#define DEBUG_LEVEL_INFO    3
#define DEBUG_LEVEL_VERBOSE 4

// Configurazione globale (per ora tutto attivo)
#define GLOBAL_DEBUG_LEVEL DEBUG_LEVEL_VERBOSE

// Flag per abilitare/disabilitare categorie specifiche
#define DEBUG_SYSTEM_ENABLED    1
#define DEBUG_WIFI_ENABLED      1
#define DEBUG_MQTT_ENABLED      1
#define DEBUG_ADC_ENABLED       1
#define DEBUG_POWER_ENABLED     1
#define DEBUG_CHARGER_ENABLED   1
#define DEBUG_OTA_ENABLED       1
#define DEBUG_WEB_ENABLED       1
#define DEBUG_STORAGE_ENABLED   1
#define DEBUG_CALIBRATION_ENABLED 1
#define DEBUG_LCD_ENABLED       1
#define DEBUG_AP_ENABLED        1

#endif // DEBUG_CONFIG_H 