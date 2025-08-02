/**
 * @file sensor_cache.h
 * @brief Sistema di cache centralizzato per i dati dei sensori
 * @details Evita letture ridondanti condividendo i dati tra display LCD e API web
 */

#ifndef SENSOR_CACHE_H
#define SENSOR_CACHE_H

#include <Arduino.h>
#include <vector>

/**
 * @brief Struttura per memorizzare tutti i dati dei sensori in cache
 */
struct SensorCache {
    // Dati ADC (tensioni e corrente)
    float batteryVoltage = 0.0f;
    float current = 0.0f;
    float solarVoltage = 0.0f;
    float supercapVoltage = 0.0f;
    float keyVoltage = 0.0f;
    
    // Temperature
    std::vector<float> temperatures;
    
    // Stati del sistema
    bool powerState = false;
    
    // Timestamp dell'ultimo aggiornamento
    unsigned long lastUpdate = 0;
    unsigned long lastTempUpdate = 0;
    
    // Flag di validità
    bool adcValid = false;
    bool tempValid = false;
};

/**
 * @brief Namespace per la gestione della cache dei sensori
 */
namespace SensorCacheManager {
    
    /**
     * @brief Inizializza il sistema di cache
     */
    void init();
    
    /**
     * @brief Aggiorna i dati ADC nella cache
     * @param forceUpdate Se true, forza l'aggiornamento anche se recente
     */
    void updateADCData(bool forceUpdate = false);
    
    /**
     * @brief Aggiorna i dati delle temperature nella cache
     * @param forceUpdate Se true, forza l'aggiornamento anche se recente
     */
    void updateTemperatureData(bool forceUpdate = false);
    
    /**
     * @brief Aggiorna lo stato del sistema nella cache
     */
    void updateSystemState();
    
    /**
     * @brief Ottiene una copia dei dati dalla cache
     * @return Struttura SensorCache con i dati attuali
     */
    SensorCache getCachedData();
    
    /**
     * @brief Ottiene i dati dalla cache, aggiornandoli se necessario
     * @param maxAge Età massima dei dati in millisecondi (default: 2000ms)
     * @return Struttura SensorCache con i dati aggiornati
     */
    SensorCache getFreshData(unsigned long maxAge = 2000);
    
    /**
     * @brief Verifica se i dati ADC sono aggiornati
     * @param maxAge Età massima in millisecondi
     * @return true se i dati sono freschi
     */
    bool isADCDataFresh(unsigned long maxAge = 2000);
    
    /**
     * @brief Verifica se i dati delle temperature sono aggiornati
     * @param maxAge Età massima in millisecondi
     * @return true se i dati sono freschi
     */
    bool isTemperatureDataFresh(unsigned long maxAge = 5000);
    
    /**
     * @brief Forza l'invalidazione della cache
     */
    void invalidateCache();
    
    /**
     * @brief Ottiene statistiche sulla cache
     * @return String con informazioni di debug
     */
    String getCacheStats();
}

#endif // SENSOR_CACHE_H 