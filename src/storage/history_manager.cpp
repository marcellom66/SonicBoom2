/**
 * @file history_manager.cpp
 * @brief Implementazione del gestore per la memorizzazione e il recupero dei dati storici dei sensori
 */

#include "history_manager.h"
#include "../utils/debug_utils.h"
#include <algorithm>

// Istanza globale del gestore storico
HistoryManager historyManager;

/**
 * @brief Costruttore della classe HistoryManager
 */
HistoryManager::HistoryManager() 
    : batteryIndex(0), currentIndex(0), solarIndex(0),
      lastBatteryTime(0), lastCurrentTime(0), lastSolarTime(0) {
    
    // Inizializza gli array per le temperature
    for (size_t i = 0; i < MAX_TEMP_SENSORS; i++) {
        temperatureIndex[i] = 0;
        lastTemperatureTime[i] = 0;
    }
}

/**
 * @brief Distruttore della classe HistoryManager
 */
HistoryManager::~HistoryManager() {
    // I vector si puliscono automaticamente
}

/**
 * @brief Inizializza il gestore storico
 */
bool HistoryManager::initialize() {
    STORAGE_DEBUG_INFO("Inizializzazione HistoryManager...");
    
    try {
        // Pre-alloca la memoria per i buffer circolari
        batteryHistory.reserve(MAX_HISTORY_POINTS);
        currentHistory.reserve(MAX_HISTORY_POINTS);
        solarHistory.reserve(MAX_HISTORY_POINTS);
        
        for (size_t i = 0; i < MAX_TEMP_SENSORS; i++) {
            temperatureHistory[i].reserve(MAX_HISTORY_POINTS);
        }
        
        STORAGE_DEBUG_INFO("HistoryManager inizializzato correttamente");
        STORAGE_DEBUG_INFO("Memoria riservata per " + String(MAX_HISTORY_POINTS) + " punti dati per sensore");
        
        return true;
    } catch (const std::exception& e) {
        STORAGE_DEBUG_ERROR("Errore nell'inizializzazione HistoryManager: " + String(e.what()));
        return false;
    } catch (...) {
        STORAGE_DEBUG_ERROR("Errore sconosciuto nell'inizializzazione HistoryManager");
        return false;
    }
}

/**
 * @brief Aggiunge un punto dati a un buffer circolare
 */
void HistoryManager::addDataPoint(std::vector<DataPoint>& buffer, size_t& index, 
                                 unsigned long& lastTime, float value) {
    unsigned long currentTime = millis();
    
    // Controllo intervallo minimo tra campioni
    if (currentTime - lastTime < MIN_INTERVAL_MS) {
        return; // Troppo presto per un nuovo campione
    }
    
    lastTime = currentTime;
    
    // Se il buffer non è ancora pieno, aggiungi semplicemente
    if (buffer.size() < MAX_HISTORY_POINTS) {
        buffer.emplace_back(currentTime, value);
        index = buffer.size() - 1;
    } else {
        // Buffer pieno, usa la logica circolare
        index = (index + 1) % MAX_HISTORY_POINTS;
        buffer[index] = DataPoint(currentTime, value);
    }
}

/**
 * @brief Aggiunge un punto dati per la tensione batteria
 */
void HistoryManager::addBatteryVoltage(float voltage) {
    if (voltage >= 0.0f && voltage <= 50.0f) { // Range di validità ragionevole
        addDataPoint(batteryHistory, batteryIndex, lastBatteryTime, voltage);
    }
}

/**
 * @brief Aggiunge un punto dati per la corrente
 */
void HistoryManager::addCurrent(float current) {
    if (current >= -100.0f && current <= 100.0f) { // Range di validità ragionevole
        addDataPoint(currentHistory, currentIndex, lastCurrentTime, current);
    }
}

/**
 * @brief Aggiunge un punto dati per la tensione del pannello solare
 */
void HistoryManager::addSolarVoltage(float voltage) {
    if (voltage >= 0.0f && voltage <= 50.0f) { // Range di validità ragionevole
        addDataPoint(solarHistory, solarIndex, lastSolarTime, voltage);
    }
}

/**
 * @brief Aggiunge un punto dati per la temperatura
 */
void HistoryManager::addTemperature(float temperature, uint8_t sensorIndex) {
    if (sensorIndex >= MAX_TEMP_SENSORS) {
        return; // Indice non valido
    }
    
    if (temperature >= -50.0f && temperature <= 150.0f) { // Range di validità ragionevole
        addDataPoint(temperatureHistory[sensorIndex], temperatureIndex[sensorIndex], 
                    lastTemperatureTime[sensorIndex], temperature);
    }
}

/**
 * @brief Ottiene i dati da un buffer circolare
 */
std::vector<DataPoint> HistoryManager::getDataFromBuffer(const std::vector<DataPoint>& buffer, 
                                                        size_t index, size_t maxPoints) {
    std::vector<DataPoint> result;
    
    if (buffer.empty()) {
        return result; // Buffer vuoto
    }
    
    size_t totalPoints = buffer.size();
    size_t pointsToReturn = (maxPoints == 0 || maxPoints > totalPoints) ? totalPoints : maxPoints;
    
    result.reserve(pointsToReturn);
    
    if (totalPoints < MAX_HISTORY_POINTS) {
        // Buffer non ancora pieno, prendi gli ultimi punti in ordine
        size_t startIndex = (totalPoints >= pointsToReturn) ? totalPoints - pointsToReturn : 0;
        for (size_t i = startIndex; i < totalPoints; i++) {
            result.push_back(buffer[i]);
        }
    } else {
        // Buffer pieno, usa la logica circolare
        size_t startIndex = (index + 1) % MAX_HISTORY_POINTS;
        size_t pointsAdded = 0;
        
        // Aggiungi i punti più vecchi prima (dal punto successivo all'ultimo inserito)
        for (size_t i = 0; i < MAX_HISTORY_POINTS && pointsAdded < pointsToReturn; i++) {
            size_t currentIndex = (startIndex + i) % MAX_HISTORY_POINTS;
            result.push_back(buffer[currentIndex]);
            pointsAdded++;
        }
        
        // Se vogliamo meno punti, prendi solo gli ultimi
        if (maxPoints > 0 && result.size() > maxPoints) {
            std::vector<DataPoint> filteredResult(result.end() - maxPoints, result.end());
            result = std::move(filteredResult);
        }
    }
    
    return result;
}

/**
 * @brief Ottiene i dati storici della tensione batteria
 */
std::vector<DataPoint> HistoryManager::getBatteryHistory(size_t maxPoints) {
    return getDataFromBuffer(batteryHistory, batteryIndex, maxPoints);
}

/**
 * @brief Ottiene i dati storici della corrente
 */
std::vector<DataPoint> HistoryManager::getCurrentHistory(size_t maxPoints) {
    return getDataFromBuffer(currentHistory, currentIndex, maxPoints);
}

/**
 * @brief Ottiene i dati storici della tensione pannello solare
 */
std::vector<DataPoint> HistoryManager::getSolarHistory(size_t maxPoints) {
    return getDataFromBuffer(solarHistory, solarIndex, maxPoints);
}

/**
 * @brief Ottiene i dati storici delle temperature
 */
std::vector<DataPoint> HistoryManager::getTemperatureHistory(uint8_t sensorIndex, size_t maxPoints) {
    if (sensorIndex >= MAX_TEMP_SENSORS) {
        return std::vector<DataPoint>(); // Ritorna vector vuoto per indice non valido
    }
    
    return getDataFromBuffer(temperatureHistory[sensorIndex], temperatureIndex[sensorIndex], maxPoints);
}

/**
 * @brief Genera una stringa JSON con tutti i dati storici
 */
String HistoryManager::getHistoryJSON() {
    // Usa un documento JSON di dimensioni appropriate
    DynamicJsonDocument doc(8192); // 8KB dovrebbero essere sufficienti
    
    try {
        // Ottieni i dati storici (limita a 100 punti per evitare overflow)
        auto batteryData = getBatteryHistory(100);
        auto currentData = getCurrentHistory(100);
        auto solarData = getSolarHistory(100);
        
        // Array per tensione batteria
        JsonArray batteryArray = doc.createNestedArray("battery");
        for (const auto& point : batteryData) {
            JsonArray dataPoint = batteryArray.createNestedArray();
            dataPoint.add(point.timestamp);
            dataPoint.add(point.value);
        }
        
        // Array per corrente
        JsonArray currentArray = doc.createNestedArray("current");
        for (const auto& point : currentData) {
            JsonArray dataPoint = currentArray.createNestedArray();
            dataPoint.add(point.timestamp);
            dataPoint.add(point.value);
        }
        
        // Array per tensione solare
        JsonArray solarArray = doc.createNestedArray("solar");
        for (const auto& point : solarData) {
            JsonArray dataPoint = solarArray.createNestedArray();
            dataPoint.add(point.timestamp);
            dataPoint.add(point.value);
        }
        
        // Array per temperature
        JsonArray temperatureArrays = doc.createNestedArray("temperatures");
        for (size_t i = 0; i < MAX_TEMP_SENSORS; i++) {
            auto tempData = getTemperatureHistory(i, 100);
            JsonArray tempArray = temperatureArrays.createNestedArray();
            for (const auto& point : tempData) {
                JsonArray dataPoint = tempArray.createNestedArray();
                dataPoint.add(point.timestamp);
                dataPoint.add(point.value);
            }
        }
        
        // Aggiungi metadati
        doc["timestamp"] = millis();
        doc["dataPoints"] = getDataPointCount();
        
        // Serializza in stringa
        String jsonString;
        serializeJson(doc, jsonString);
        
        return jsonString;
        
    } catch (const std::exception& e) {
        STORAGE_DEBUG_ERROR("Errore nella generazione JSON: " + String(e.what()));
        return "{\"error\":\"Errore nella generazione dei dati storici\"}";
    } catch (...) {
        STORAGE_DEBUG_ERROR("Errore sconosciuto nella generazione JSON");
        return "{\"error\":\"Errore sconosciuto nella generazione dei dati storici\"}";
    }
}

/**
 * @brief Pulisce tutti i dati storici
 */
void HistoryManager::clearHistory() {
    STORAGE_DEBUG_INFO("Cancellazione dati storici...");
    
    batteryHistory.clear();
    currentHistory.clear();
    solarHistory.clear();
    
    for (size_t i = 0; i < MAX_TEMP_SENSORS; i++) {
        temperatureHistory[i].clear();
        temperatureIndex[i] = 0;
        lastTemperatureTime[i] = 0;
    }
    
    batteryIndex = 0;
    currentIndex = 0;
    solarIndex = 0;
    lastBatteryTime = 0;
    lastCurrentTime = 0;
    lastSolarTime = 0;
    
    STORAGE_DEBUG_INFO("Dati storici cancellati");
}

/**
 * @brief Ottiene il numero di punti dati memorizzati
 */
size_t HistoryManager::getDataPointCount() {
    return batteryHistory.size(); // Tutti i buffer dovrebbero avere dimensioni simili
} 