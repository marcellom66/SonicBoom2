/**
 * @file history_manager.h
 * @brief Gestore per la memorizzazione e il recupero dei dati storici dei sensori
 * @details Sistema di gestione dati storici ottimizzato per ESP32 con buffer circolare
 */

#ifndef HISTORY_MANAGER_H
#define HISTORY_MANAGER_H

#include <Arduino.h>
#include <vector>
#include <ArduinoJson.h>

/**
 * @brief Struttura per memorizzare un singolo punto dati storico
 */
struct DataPoint {
    unsigned long timestamp;  ///< Timestamp in millisecondi
    float value;             ///< Valore del sensore
    
    DataPoint() : timestamp(0), value(0.0f) {}
    DataPoint(unsigned long ts, float val) : timestamp(ts), value(val) {}
};

/**
 * @brief Classe per la gestione dei dati storici dei sensori
 * @details Utilizza buffer circolari per memorizzare efficientemente i dati storici
 *          mantenendo un footprint di memoria limitato per sistemi embedded
 */
class HistoryManager {
public:
    /**
     * @brief Costruttore della classe HistoryManager
     */
    HistoryManager();
    
    /**
     * @brief Distruttore della classe HistoryManager
     */
    ~HistoryManager();
    
    /**
     * @brief Inizializza il gestore storico
     * @return true se l'inizializzazione è riuscita, false altrimenti
     */
    bool initialize();
    
    /**
     * @brief Aggiunge un punto dati per la tensione batteria
     * @param voltage Tensione della batteria in volt
     */
    void addBatteryVoltage(float voltage);
    
    /**
     * @brief Aggiunge un punto dati per la corrente
     * @param current Corrente in ampere
     */
    void addCurrent(float current);
    
    /**
     * @brief Aggiunge un punto dati per la tensione del pannello solare
     * @param voltage Tensione del pannello solare in volt
     */
    void addSolarVoltage(float voltage);
    
    /**
     * @brief Aggiunge un punto dati per la temperatura
     * @param temperature Temperatura in gradi Celsius
     * @param sensorIndex Indice del sensore (0-3)
     */
    void addTemperature(float temperature, uint8_t sensorIndex = 0);
    
    /**
     * @brief Ottiene i dati storici della tensione batteria
     * @param maxPoints Numero massimo di punti da restituire (0 = tutti)
     * @return Vector dei punti dati
     */
    std::vector<DataPoint> getBatteryHistory(size_t maxPoints = 0);
    
    /**
     * @brief Ottiene i dati storici della corrente
     * @param maxPoints Numero massimo di punti da restituire (0 = tutti)
     * @return Vector dei punti dati
     */
    std::vector<DataPoint> getCurrentHistory(size_t maxPoints = 0);
    
    /**
     * @brief Ottiene i dati storici della tensione pannello solare
     * @param maxPoints Numero massimo di punti da restituire (0 = tutti)
     * @return Vector dei punti dati
     */
    std::vector<DataPoint> getSolarHistory(size_t maxPoints = 0);
    
    /**
     * @brief Ottiene i dati storici delle temperature
     * @param sensorIndex Indice del sensore (0-3)
     * @param maxPoints Numero massimo di punti da restituire (0 = tutti)
     * @return Vector dei punti dati
     */
    std::vector<DataPoint> getTemperatureHistory(uint8_t sensorIndex = 0, size_t maxPoints = 0);
    
    /**
     * @brief Genera una stringa JSON con tutti i dati storici
     * @return Stringa JSON formattata per i grafici web
     */
    String getHistoryJSON();
    
    /**
     * @brief Pulisce tutti i dati storici
     */
    void clearHistory();
    
    /**
     * @brief Ottiene il numero di punti dati memorizzati
     * @return Numero di punti dati per ogni tipo di sensore
     */
    size_t getDataPointCount();

private:
    static const size_t MAX_HISTORY_POINTS = 2880; ///< 48 ore a 1 minuto di intervallo (o 24 ore a 30 sec)
    static const size_t MAX_TEMP_SENSORS = 4;      ///< Numero massimo di sensori di temperatura
    static const unsigned long MIN_INTERVAL_MS = 15000; ///< Intervallo minimo tra i campioni (15 secondi per test più veloce)
    
    // Buffer circolari per i diversi tipi di dati
    std::vector<DataPoint> batteryHistory;
    std::vector<DataPoint> currentHistory;
    std::vector<DataPoint> solarHistory;
    std::vector<DataPoint> temperatureHistory[MAX_TEMP_SENSORS];
    
    // Indici per i buffer circolari
    size_t batteryIndex;
    size_t currentIndex;
    size_t solarIndex;
    size_t temperatureIndex[MAX_TEMP_SENSORS];
    
    // Timestamp dell'ultimo campione per ciascun tipo
    unsigned long lastBatteryTime;
    unsigned long lastCurrentTime;
    unsigned long lastSolarTime;
    unsigned long lastTemperatureTime[MAX_TEMP_SENSORS];
    
    /**
     * @brief Aggiunge un punto dati a un buffer circolare
     * @param buffer Buffer di destinazione
     * @param index Indice attuale nel buffer
     * @param lastTime Ultimo timestamp registrato
     * @param value Valore da aggiungere
     */
    void addDataPoint(std::vector<DataPoint>& buffer, size_t& index, 
                     unsigned long& lastTime, float value);
    
    /**
     * @brief Ottiene i dati da un buffer circolare
     * @param buffer Buffer sorgente
     * @param index Indice attuale nel buffer
     * @param maxPoints Numero massimo di punti da restituire
     * @return Vector dei punti dati ordinati cronologicamente
     */
    std::vector<DataPoint> getDataFromBuffer(const std::vector<DataPoint>& buffer, 
                                           size_t index, size_t maxPoints);
};

// Istanza globale del gestore storico
extern HistoryManager historyManager;

#endif // HISTORY_MANAGER_H 