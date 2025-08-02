#pragma once

// Sistema di controllo performance debug - SonicBoom
// Controllo semplice per disabilitare debug verbosi che causano rallentamenti

// Controllo performance - set to false per disabilitare debug verbosi
#ifndef PERFORMANCE_DEBUG_ENABLED
    #define PERFORMANCE_DEBUG_ENABLED false  // Default: debug verbosi disabilitati
#endif

// Macro semplici per controllo performance
#if PERFORMANCE_DEBUG_ENABLED
    #define PERF_DEBUG_PRINT(x)      Serial.print(x)
    #define PERF_DEBUG_PRINTLN(x)    Serial.println(x)  
    #define PERF_DEBUG_PRINTF(...)   Serial.printf(__VA_ARGS__)
#else
    #define PERF_DEBUG_PRINT(x)      // Disabilitato
    #define PERF_DEBUG_PRINTLN(x)    // Disabilitato
    #define PERF_DEBUG_PRINTF(...)   // Disabilitato
#endif

// Mantieni sempre attivi solo i messaggi critici del sistema
#define CRITICAL_PRINT(x)     Serial.print(x)
#define CRITICAL_PRINTLN(x)   Serial.println(x)
#define CRITICAL_PRINTF(...)  Serial.printf(__VA_ARGS__)

// Per abilitare tutti i debug quando necessario, cambia sopra:
// #define PERFORMANCE_DEBUG_ENABLED true