/**
 * @file sensor_cache.cpp
 * @brief Implementazione del sistema di cache centralizzato per i dati dei sensori
 */

#include "sensor_cache.h"
#include "../hardware/adc_manager.h"
#include "../hardware/temp_sensor.h"
#include "../network/web_interface.h"
#include "../utils/debug_utils.h"
#include "../supercap_charger_integration.h" // Include per accesso al sistema di ricarica

// Dichiarazioni esterne
extern TempSensor tempSensor;
extern SupercapCharger* supercap_charger;
extern bool charging_system_enabled;

namespace SensorCacheManager {
    
    // Cache globale dei dati
    static SensorCache cache;
    
    // Statistiche di utilizzo
    static unsigned long cacheHits = 0;
    static unsigned long cacheMisses = 0;
    static unsigned long adcReads = 0;
    static unsigned long tempReads = 0;
    
    /**
     * @brief Inizializza il sistema di cache
     */
    void init() {
        cache = SensorCache(); // Reset della cache
        cache.temperatures.reserve(4); // Pre-alloca spazio per 4 sensori
        
        cacheHits = 0;
        cacheMisses = 0;
        adcReads = 0;
        tempReads = 0;
        
        SYS_DEBUG_INFO("Sistema cache sensori inizializzato");
    }
    
    /**
     * @brief Aggiorna i dati ADC nella cache
     */
    void updateADCData(bool forceUpdate) {
        unsigned long currentTime = millis();
        
        // Controlla se è necessario aggiornare
        if (!forceUpdate && cache.adcValid && 
            (currentTime - cache.lastUpdate) < 1500) { // Cache valida per 1.5 secondi
            cacheHits++;
            return;
        }
        
        cacheMisses++;
        adcReads++;
        
        try {
            // Legge tutti i canali ADC una sola volta
            ADCManager::ADCValues adc_values = ADCManager::readAllChannels(true);
            
            // Aggiorna la cache
            cache.batteryVoltage = adc_values.voltage[0];
            
            // *** CORRENTE INTELLIGENTE: USA SISTEMA RICARICA SE DISPONIBILE ***
            if (charging_system_enabled && supercap_charger != nullptr) {
                // Usa la corrente dal sistema di ricarica (gestisce automaticamente quando DC/DC è attivo)
                cache.current = supercap_charger->getChargeCurrent();
                SYS_DEBUG_VERBOSE("Cache: Corrente dal sistema ricarica: " + String(cache.current, 3) + "A");
            } else {
                // Fallback alla lettura ADC diretta se sistema ricarica non disponibile
                cache.current = adc_values.current;
                SYS_DEBUG_VERBOSE("Cache: Corrente da ADC (fallback): " + String(cache.current, 3) + "A");
            }
            
            cache.solarVoltage = adc_values.voltage[2];
            
            // *** FIX TEMPORANEO: USA SEMPRE LETTURA ADC DIRETTA PER DISPLAY ***
            // Il sistema "intelligente" usa cache diagnostico vecchio che causa letture errate
                cache.supercapVoltage = adc_values.voltage[3];
            SYS_DEBUG_VERBOSE("Cache: Tensione supercap ADC DIRETTA per display: " + String(cache.supercapVoltage, 3) + "V (fix cache diagnostico vecchio)");
            
            cache.keyVoltage = adc_values.voltage[4];
            
            cache.lastUpdate = currentTime;
            cache.adcValid = true;
            
            SYS_DEBUG_VERBOSE("Cache ADC aggiornata: Batt=" + String(cache.batteryVoltage, 1) + 
                            "V, I=" + String(cache.current, 1) + "A, SC=" + String(cache.supercapVoltage, 1) + "V");
            
        } catch (const std::exception& e) {
            SYS_DEBUG_ERROR("Errore aggiornamento cache ADC: " + String(e.what()));
            cache.adcValid = false;
        } catch (...) {
            SYS_DEBUG_ERROR("Errore sconosciuto aggiornamento cache ADC");
            cache.adcValid = false;
        }
    }
    
    /**
     * @brief Aggiorna i dati delle temperature nella cache
     */
    void updateTemperatureData(bool forceUpdate) {
        unsigned long currentTime = millis();
        
        // Controlla se è necessario aggiornare
        if (!forceUpdate && cache.tempValid && 
            (currentTime - cache.lastTempUpdate) < 4000) { // Cache valida per 4 secondi
            cacheHits++;
            return;
        }
        
        cacheMisses++;
        tempReads++;
        
        try {
            // Legge le temperature una sola volta
            std::vector<float> temperatures = tempSensor.readTemperatures();
            
            // Aggiorna la cache
            cache.temperatures = temperatures;
            cache.lastTempUpdate = currentTime;
            cache.tempValid = true;
            
            SYS_DEBUG_VERBOSE("Cache temperature aggiornata: " + String(temperatures.size()) + " sensori");
            
        } catch (const std::exception& e) {
            SYS_DEBUG_ERROR("Errore aggiornamento cache temperature: " + String(e.what()));
            cache.tempValid = false;
        } catch (...) {
            SYS_DEBUG_ERROR("Errore sconosciuto aggiornamento cache temperature");
            cache.tempValid = false;
        }
    }
    
    /**
     * @brief Aggiorna lo stato del sistema nella cache
     */
    void updateSystemState() {
        cache.powerState = getSystemPowerState();
    }
    
    /**
     * @brief Ottiene una copia dei dati dalla cache
     */
    SensorCache getCachedData() {
        cacheHits++;
        return cache;
    }
    
    /**
     * @brief Ottiene i dati dalla cache, aggiornandoli se necessario
     */
    SensorCache getFreshData(unsigned long maxAge) {
        unsigned long currentTime = millis();
        
        // Aggiorna ADC se necessario
        if (!cache.adcValid || (currentTime - cache.lastUpdate) > maxAge) {
            updateADCData(false);
        }
        
        // Aggiorna temperature se necessario (con timeout più lungo)
        if (!cache.tempValid || (currentTime - cache.lastTempUpdate) > (maxAge * 2)) {
            updateTemperatureData(false);
        }
        
        // Aggiorna sempre lo stato del sistema (è veloce)
        updateSystemState();
        
        return cache;
    }
    
    /**
     * @brief Verifica se i dati ADC sono aggiornati
     */
    bool isADCDataFresh(unsigned long maxAge) {
        return cache.adcValid && ((millis() - cache.lastUpdate) <= maxAge);
    }
    
    /**
     * @brief Verifica se i dati delle temperature sono aggiornati
     */
    bool isTemperatureDataFresh(unsigned long maxAge) {
        return cache.tempValid && ((millis() - cache.lastTempUpdate) <= maxAge);
    }
    
    /**
     * @brief Forza l'invalidazione della cache
     */
    void invalidateCache() {
        cache.adcValid = false;
        cache.tempValid = false;
        SYS_DEBUG_INFO("Cache sensori invalidata");
    }
    
    /**
     * @brief Ottiene statistiche sulla cache
     */
    String getCacheStats() {
        float hitRate = 0.0f;
        unsigned long totalRequests = cacheHits + cacheMisses;
        
        if (totalRequests > 0) {
            hitRate = (float)cacheHits / totalRequests * 100.0f;
        }
        
        String stats = "=== STATISTICHE CACHE SENSORI ===\n";
        stats += "Hit rate: " + String(hitRate, 1) + "% (" + String(cacheHits) + "/" + String(totalRequests) + ")\n";
        stats += "Letture ADC: " + String(adcReads) + "\n";
        stats += "Letture Temperature: " + String(tempReads) + "\n";
        stats += "ADC valido: " + String(cache.adcValid ? "SI" : "NO");
        if (cache.adcValid) {
            stats += " (età: " + String(millis() - cache.lastUpdate) + "ms)";
        }
        stats += "\n";
        stats += "Temp valido: " + String(cache.tempValid ? "SI" : "NO");
        if (cache.tempValid) {
            stats += " (età: " + String(millis() - cache.lastTempUpdate) + "ms)";
        }
        stats += "\n";
        
        return stats;
    }

    void updateFromADC() {
        // Ottieni valori ADC freschi
        ADCManager::ADCValues adc_values = ADCManager::readAllChannels();
        
        // *** LOG TRACCIAMENTO: ADC → SENSOR CACHE ***
        SYS_DEBUG_INFO("🔄 SENSOR CACHE: Aggiornamento da ADC Manager");
        SYS_DEBUG_INFO("   ADC[0] BATT/C: " + String(adc_values.voltage[0], 3) + "V (raw=" + String(adc_values.raw[0]) + ")");
        SYS_DEBUG_INFO("   ADC[3] SUPERCAP/SC: " + String(adc_values.voltage[3], 3) + "V (raw=" + String(adc_values.raw[3]) + ")");

        // Aggiorna cache con timestamp
        unsigned long now = millis();
        
        cache.batteryVoltage = adc_values.voltage[0];     // ADC[0] → "C" display
        cache.supercapVoltage = adc_values.voltage[3];    // ADC[3] → "SC" display  
        cache.current = adc_values.current;               // Corrente calcolata
        cache.solarVoltage = adc_values.voltage[2];       // ADC[2] → solare
        cache.keyVoltage = adc_values.voltage[4];         // ADC[4] → chiave
        cache.lastUpdate = now;
        cache.adcValid = true;

        // *** LOG TRACCIAMENTO: SENSOR CACHE → DISPLAY/WEB ***
        SYS_DEBUG_INFO("📤 SENSOR CACHE: Valori processati per Display/Web:");
        SYS_DEBUG_INFO("   batteryVoltage (→ Display 'C'): " + String(cache.batteryVoltage, 3) + "V");
        SYS_DEBUG_INFO("   supercapVoltage (→ Display 'SC'): " + String(cache.supercapVoltage, 3) + "V");
        SYS_DEBUG_INFO("   current: " + String(cache.current, 3) + "A");
        SYS_DEBUG_INFO("   → PROSSIMO: Display LCD formatVoltage() e Web /sensors");
    }
} 