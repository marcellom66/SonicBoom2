/**
 * @file debug_utils.h
 * @brief Sistema di gestione debug centralizzato per il progetto Sonic Boom
 * 
 * Questo sistema permette di controllare i messaggi di debug per categoria e livello,
 * rendendo il terminale pulito e mostrando solo i messaggi di interesse.
 */

#ifndef DEBUG_UTILS_H
#define DEBUG_UTILS_H

#include <Arduino.h>

// ===== MACRO UNIVERSALI CHE FUNZIONANO SEMPRE =====
// Tutte le macro mappano su "non fare nulla" per ora

// Debug macro che accettano qualsiasi numero di parametri
#define DEBUG_PRINT(...) do { (void)0; } while(0)
#define DEBUG_PRINTLN(...) do { (void)0; } while(0)
#define DEBUG_PRINTF(...) do { (void)0; } while(0)
#define DEBUG_VERBOSE_PRINT(...) do { (void)0; } while(0)
#define DEBUG_VERBOSE_PRINTLN(...) do { (void)0; } while(0)
#define DEBUG_VERBOSE_PRINTF(...) do { (void)0; } while(0)
#define DEBUG_CRITICAL_PRINT(...) do { (void)0; } while(0)
#define DEBUG_CRITICAL_PRINTLN(...) do { (void)0; } while(0)
#define DEBUG_CRITICAL_PRINTF(...) do { (void)0; } while(0)

// Macro con categoria (ignorano la categoria)
#define DEBUG_INFO_PRINT(...) do { (void)0; } while(0)
#define DEBUG_INFO_PRINTLN(...) do { (void)0; } while(0)
#define DEBUG_INFO_PRINTF(...) do { (void)0; } while(0)
#define DEBUG_WARNING_PRINT(...) do { (void)0; } while(0)
#define DEBUG_WARNING_PRINTLN(...) do { (void)0; } while(0)
#define DEBUG_WARNING_PRINTF(...) do { (void)0; } while(0)
#define DEBUG_ERROR_PRINT(...) do { (void)0; } while(0)
#define DEBUG_ERROR_PRINTLN(...) do { (void)0; } while(0)
#define DEBUG_ERROR_PRINTF(...) do { (void)0; } while(0)

// Macro specializzate per categorie (tutte disabilitate per ora)
#define SYS_DEBUG_INFO(...) do { (void)0; } while(0)
#define SYS_DEBUG_VERBOSE(...) do { (void)0; } while(0)
#define SYS_DEBUG_ERROR(...) do { (void)0; } while(0)
#define SYS_DEBUG_WARNING(...) do { (void)0; } while(0)

#define CAL_DEBUG_INFO(...) do { (void)0; } while(0)
#define CAL_DEBUG_VERBOSE(...) do { (void)0; } while(0)
#define CAL_DEBUG_WARNING(...) do { (void)0; } while(0)
#define CAL_DEBUG_ERROR(...) do { (void)0; } while(0)

#define LCD_DEBUG_INFO(...) do { (void)0; } while(0)
#define LCD_DEBUG_VERBOSE(...) do { (void)0; } while(0)

#define POWER_DEBUG_INFO(...) do { (void)0; } while(0)

#define CHARGER_DEBUG_INFO(...) do { (void)0; } while(0)

#define AP_DEBUG_INFO(...) do { (void)0; } while(0)
#define AP_DEBUG_ERROR(...) do { (void)0; } while(0)

#define OTA_DEBUG_INFO(...) do { (void)0; } while(0)
#define OTA_DEBUG_ERROR(...) do { (void)0; } while(0)
#define OTA_DEBUG_WARNING(...) do { (void)0; } while(0)

#define ADC_DEBUG_INFO(...) do { (void)0; } while(0)
#define ADC_DEBUG_VERBOSE(...) do { (void)0; } while(0)

#define WEB_DEBUG_INFO(...) do { (void)0; } while(0)

#define STORAGE_DEBUG_INFO(...) do { (void)0; } while(0)
#define STORAGE_DEBUG_ERROR(...) do { (void)0; } while(0)

#define WIFI_DEBUG_INFO(...) do { (void)0; } while(0)
#define WIFI_DEBUG_WARNING(...) do { (void)0; } while(0)
#define WIFI_DEBUG_ERROR(...) do { (void)0; } while(0)

#define CHARGER_DEBUG_ERROR(...) do { (void)0; } while(0)
#define CHARGER_DEBUG_WARNING(...) do { (void)0; } while(0)
#define CHARGER_DEBUG_VERBOSE(...) do { (void)0; } while(0)

#endif // DEBUG_UTILS_H 