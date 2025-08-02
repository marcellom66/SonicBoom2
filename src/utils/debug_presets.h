/**
 * @file debug_presets.h
 * @brief Configurazioni predefinite per il sistema di debug
 * 
 * Questo file contiene funzioni di utilità per configurare rapidamente
 * il sistema di debug per diversi scenari di sviluppo e produzione.
 */

#ifndef DEBUG_PRESETS_H
#define DEBUG_PRESETS_H

// ===== MACRO PRESETS DEBUG DISABILITATE =====
// Tutte le funzioni di configurazione debug sono ora vuote

// Funzioni di configurazione debug (tutte vuote)
#define debugInit() do { (void)0; } while(0)
#define debugSetGlobalLevel(...) do { (void)0; } while(0)
#define debugSetCategoryLevel(...) do { (void)0; } while(0)
#define debugEnableOnlyCategory(...) do { (void)0; } while(0)
#define debugDisableAll() do { (void)0; } while(0)
#define debugErrorsOnly() do { (void)0; } while(0)
#define debugShowConfig() do { (void)0; } while(0)

// Preset di configurazione (tutti vuoti)
#define debugConfigDevelopment() do { (void)0; } while(0)
#define debugConfigProduction() do { (void)0; } while(0)
#define debugConfigTesting() do { (void)0; } while(0)
#define debugConfigNetwork() do { (void)0; } while(0)
#define debugConfigPower() do { (void)0; } while(0)
#define debugConfigWeb() do { (void)0; } while(0)
#define debugConfigClean() do { (void)0; } while(0)
#define debugConfigNetworkStable() do { (void)0; } while(0)
#define debugApplyConfig(...) do { (void)0; } while(0)
#define debugShowMenu() do { (void)0; } while(0)

#endif // DEBUG_PRESETS_H 