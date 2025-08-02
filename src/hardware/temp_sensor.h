/**
 * @file temp_sensor.h
 * @brief Interfaccia per i sensori di temperatura DS18B20 utilizzando OneWireNg
 * @author Marcello Mangione
 * @date 2024
 * 
 * Questo file contiene l'implementazione del driver per i sensori di temperatura
 * DS18B20 utilizzando la libreria OneWireNg, compatibile con ESP32-C6.
 */

#pragma once

#include <Arduino.h>
#include <vector>
#include <cstdint>

/**
 * @class TempSensor
 * @brief Gestisce i sensori di temperatura DS18B20 su bus OneWire
 */
class TempSensor {
public:
    /**
     * @brief Costruttore
     * @param pin Pin GPIO a cui sono collegati i sensori
     */
    TempSensor(uint8_t pin);
    
    /**
     * @brief Inizializza i sensori
     * @return true se almeno un sensore è stato trovato e inizializzato
     */
    bool begin();
    
    /**
     * @brief Effettua una scansione per trovare i sensori sul bus
     * @return Numero di sensori trovati
     */
    size_t scanSensors();
    
    /**
     * @brief Legge la temperatura da tutti i sensori
     * @return Vector con le temperature lette. NAN per sensori con errori
     */
    std::vector<float> readTemperatures();
    
    /**
     * @brief Legge la temperatura da un sensore specifico
     * @param id ID ROM del sensore
     * @return Temperatura letta o DEVICE_DISCONNECTED_C in caso di errore
     */
    float readTemperature(const uint8_t* id);
    
    /**
     * @brief Restituisce il numero di sensori trovati
     * @return Numero di sensori
     */
    size_t getSensorCount();
    
    /**
     * @brief Verifica se i sensori sono stati inizializzati
     * @return true se inizializzati
     */
    bool isInitialized() const;
    
    /**
     * @brief Restituisce il numero di errori dall'ultimo reset
     * @return Contatore errori
     */
    uint32_t getErrorCount() const { return _errorCount; }
    
    /**
     * @brief Resetta il contatore degli errori
     */
    void resetErrorCount() { _errorCount = 0; }
    
    /**
     * @brief Restituisce il timestamp dell'ultimo errore
     * @return Timestamp in millisecondi
     */
    unsigned long getLastErrorTime() const { return _lastErrorTime; }

private:
    uint8_t _pin;                         ///< Pin GPIO utilizzato
    bool _initialized;                    ///< Flag di inizializzazione
    bool _useCRC;                        ///< Flag per abilitare verifica CRC
    uint32_t _errorCount;                ///< Contatore errori
    unsigned long _lastErrorTime;         ///< Timestamp ultimo errore
    unsigned long _lastReadTime;          ///< Timestamp ultima lettura
    std::vector<uint64_t> _sensorIds;    ///< Array degli ID dei sensori
    std::vector<float> _lastTemperatures; ///< Cache delle ultime temperature lette
    
    static constexpr float DEVICE_DISCONNECTED_C = -127.0f;  ///< Valore di errore
}; 