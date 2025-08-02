/**
 * @file temp_sensor.cpp
 * @brief Implementazione dei sensori di temperatura DS18B20 con OneWireNg
 * @author Marcello Mangione
 * @date 2024
 */

#include "temp_sensor.h"
#include "../core/config.h"
#include <OneWireNg.h>
#include <OneWireNg_CurrentPlatform.h>
#include <drivers/DSTherm.h>
#include <utils/Placeholder.h>

// Costruttore
TempSensor::TempSensor(uint8_t pin) : _pin(pin), _initialized(false), _lastReadTime(0) {
    // Salva il pin e inizializza gli array
    _sensorIds.clear();
    
    // Abilita il CRC per tutte le operazioni
    _useCRC = true;
    _errorCount = 0;
    _lastErrorTime = 0;
}

// Inizializzazione
bool TempSensor::begin() {
    Serial.println("Inizializzazione sensori di temperatura...");
    
    // Reset della lista sensori
    _sensorIds.clear();
    
    // Effettua la scansione dei sensori
    size_t count = scanSensors();
    
    // Imposta il flag di inizializzazione
    _initialized = (count > 0);
    
    if (_initialized) {
        Serial.printf("Inizializzazione completata con successo. Trovati %d sensori.\n", count);
    } else {
        Serial.println("ERRORE: Nessun sensore trovato durante l'inizializzazione");
    }
    
    return _initialized;
}

// Scansione sensori
size_t TempSensor::scanSensors() {
    _sensorIds.clear();
    
    Serial.println("Inizio scansione sensori DS18B20...");
    Serial.printf("Pin OneWire: GPIO%d\n", _pin);
    
    try {
        // Crea un'istanza di OneWireNg con pullup abilitato
        OneWireNg_CurrentPlatform ow(_pin, true);
        DSTherm drv(ow);
        
        // Verifica presenza dispositivi
        if (ow.reset() != OneWireNg::EC_SUCCESS) {
            Serial.println("Nessun dispositivo rilevato sul bus");
            return 0;
        }
        
        Serial.println("Bus OneWire OK - dispositivi presenti");
        
        // Array per memorizzare gli ID ROM dei sensori
        OneWireNg::Id id;
        
        // Inizializza la ricerca
        ow.searchReset();
        delay(100); // Breve pausa dopo il reset
        
        // Cerca tutti i sensori sul bus
        while (ow.search(id) == OneWireNg::EC_SUCCESS) {
            // Verifica se è un sensore DS18xxx
            if (id[0] == DSTherm::DS18B20 || 
                id[0] == DSTherm::DS18S20 || 
                id[0] == DSTherm::DS1822) {
                
                // Stampa l'ID del sensore
                Serial.print("Trovato sensore DS18xxx con ID: ");
                for (size_t i = 0; i < sizeof(id); i++) {
                    if (id[i] < 0x10) Serial.print("0");
                    Serial.print(id[i], HEX);
                }
                Serial.println();
                
                // Verifica il CRC dell'ID
                uint8_t crc = ow.crc8(id, 7);
                if (crc != id[7]) {
                    Serial.println("ERRORE: CRC dell'ID non valido, sensore ignorato");
                    continue;
                }
                
                // Converti l'ID in un uint64_t e salvalo
                uint64_t romId = 0;
                for (size_t i = 0; i < sizeof(id); i++) {
                    romId |= static_cast<uint64_t>(id[i]) << (i * 8);
                }
                
                // Verifica se questo ID è già stato trovato
                bool isDuplicate = false;
                for (const auto& existingId : _sensorIds) {
                    if (existingId == romId) {
                        isDuplicate = true;
                        break;
                    }
                }
                
                if (!isDuplicate) {
                    _sensorIds.push_back(romId);
                }
            }
        }
        
    } catch (const std::exception& e) {
        Serial.print("Errore durante la scansione: ");
        Serial.println(e.what());
        return 0;
    } catch (...) {
        Serial.println("Errore sconosciuto durante la scansione");
        return 0;
    }
    
    Serial.printf("Trovati %d sensori DS18xxx\n", _sensorIds.size());
    return _sensorIds.size();
}

// Lettura temperatura da tutti i sensori
std::vector<float> TempSensor::readTemperatures() {
    std::vector<float> temps;
    
    if (!_initialized || _sensorIds.empty()) {
        Serial.println("ERRORE: Sensori non inizializzati o nessun sensore trovato");
        return temps;
    }
    
    // Controllo anti-rimbalzo per evitare letture troppo frequenti
    unsigned long currentTime = millis();
    if (currentTime - _lastReadTime < 2000) { // Minimo 2 secondi tra le letture
        return _lastTemperatures;
    }
    
    try {
        // Crea un'istanza di OneWireNg con pullup abilitato
        OneWireNg_CurrentPlatform ow(_pin, true);
        
        // Per ogni sensore trovato
        for (size_t i = 0; i < _sensorIds.size(); i++) {
            float temp = NAN;
            
            // Converti l'ID uint64_t in Id
            OneWireNg::Id id;
            uint64_t romId = _sensorIds[i];
            for (size_t j = 0; j < sizeof(id); j++) {
                id[j] = (romId >> (j * 8)) & 0xFF;
            }
            
            // Reset e selezione del sensore per avviare la conversione
            if (ow.reset() != OneWireNg::EC_SUCCESS || 
                ow.addressSingle(id) != OneWireNg::EC_SUCCESS) {
                Serial.printf("ERRORE: Impossibile selezionare il sensore %d\n", i);
                temps.push_back(NAN);
                continue;
            }
            
            // Avvia la conversione della temperatura
            uint8_t cmd = 0x44;  // Convert T command for DS18B20
            ow.writeBytes(&cmd, 1);
            
            // Attendi il completamento della conversione (750ms per 12 bit)
            delay(750);
            
            // Reset e selezione del sensore per leggere lo scratchpad
            if (ow.reset() != OneWireNg::EC_SUCCESS || 
                ow.addressSingle(id) != OneWireNg::EC_SUCCESS) {
                Serial.printf("ERRORE: Impossibile selezionare il sensore %d per la lettura\n", i);
                temps.push_back(NAN);
                continue;
            }
            
            // Leggi lo scratchpad
            uint8_t scratchpadData[9];
            cmd = 0xBE;  // Read Scratchpad command for DS18B20
            ow.writeBytes(&cmd, 1);
            ow.readBytes(scratchpadData, 9);
            
            // Verifica il CRC
            if (ow.crc8(scratchpadData, 8) != scratchpadData[8]) {
                Serial.printf("ERRORE: CRC scratchpad non valido per sensore %d\n", i);
                temps.push_back(NAN);
                continue;
            }
            
            // Calcola la temperatura in base al tipo di sensore
            int16_t rawTemp = (((int16_t)scratchpadData[1]) << 8) | scratchpadData[0];
            if (id[0] == 0x10) { // DS18S20
                temp = (float)rawTemp * 0.5f;
            } else {
                temp = (float)rawTemp * 0.0625f;
            }
            
            // Validazione del valore
            if (temp < -55.0f || temp > 125.0f) {
                Serial.printf("ERRORE: Temperatura fuori range per sensore %d: %.1f°C\n", i, temp);
                temps.push_back(NAN);
            } else {
                temps.push_back(temp);
                // Reset contatore errori se lettura ok
                if (_errorCount > 0) _errorCount--;
            }
        }
        
        // Aggiorna il timestamp dell'ultima lettura e salva i valori
        _lastReadTime = currentTime;
        _lastTemperatures = temps;
        
    } catch (const std::exception& e) {
        Serial.print("Errore durante la lettura: ");
        Serial.println(e.what());
        _errorCount++;
        return _lastTemperatures;
    } catch (...) {
        Serial.println("Errore sconosciuto durante la lettura");
        _errorCount++;
        return _lastTemperatures;
    }
    
    return temps;
}

// Lettura temperatura da un sensore specifico
float TempSensor::readTemperature(const uint8_t* id) {
    if (!isInitialized()) {
        return DEVICE_DISCONNECTED_C;
    }

    try {
        // Crea un'istanza di OneWireNg con pullup abilitato
        OneWireNg_CurrentPlatform ow(_pin, true);

        // Converti l'array uint8_t in OneWireNg::Id
        OneWireNg::Id romId;
        memcpy(romId, id, sizeof(OneWireNg::Id));
        
        // Reset e selezione del sensore per avviare la conversione
        if (ow.reset() != OneWireNg::EC_SUCCESS || 
            ow.addressSingle(romId) != OneWireNg::EC_SUCCESS) {
            Serial.println("ERRORE: Impossibile selezionare il sensore");
            return DEVICE_DISCONNECTED_C;
        }
        
        // Avvia la conversione della temperatura
        uint8_t cmd = 0x44;  // Convert T command for DS18B20
        ow.writeBytes(&cmd, 1);
        
        // Attendi il completamento della conversione (750ms per 12 bit)
        delay(750);
        
        // Reset e selezione del sensore per leggere lo scratchpad
        if (ow.reset() != OneWireNg::EC_SUCCESS || 
            ow.addressSingle(romId) != OneWireNg::EC_SUCCESS) {
            Serial.println("ERRORE: Impossibile selezionare il sensore per la lettura");
            return DEVICE_DISCONNECTED_C;
        }
        
        // Leggi lo scratchpad
        uint8_t scratchpadData[9];
        cmd = 0xBE;  // Read Scratchpad command for DS18B20
        ow.writeBytes(&cmd, 1);
        ow.readBytes(scratchpadData, 9);
        
        // Verifica il CRC
        if (ow.crc8(scratchpadData, 8) != scratchpadData[8]) {
            Serial.println("ERRORE: CRC scratchpad non valido");
            return DEVICE_DISCONNECTED_C;
        }
        
        // Calcola la temperatura in base al tipo di sensore
        int16_t rawTemp = (((int16_t)scratchpadData[1]) << 8) | scratchpadData[0];
        float temp;
        if (id[0] == 0x10) { // DS18S20
            temp = (float)rawTemp * 0.5f;
        } else {
            temp = (float)rawTemp * 0.0625f;
        }
        
        // Validazione del valore
        if (temp < -55.0f || temp > 125.0f) {
            Serial.printf("ERRORE: Temperatura fuori range: %.1f°C\n", temp);
            return DEVICE_DISCONNECTED_C;
        }
        
        return temp;

    } catch (const std::exception& e) {
        Serial.print("Errore durante la lettura: ");
        Serial.println(e.what());
        return DEVICE_DISCONNECTED_C;
    } catch (...) {
        Serial.println("Errore sconosciuto durante la lettura");
        return DEVICE_DISCONNECTED_C;
    }
}

// Ottieni il numero di sensori
size_t TempSensor::getSensorCount() {
    return _sensorIds.size();
}

// Verifica se è inizializzato
bool TempSensor::isInitialized() const {
    return _initialized;
} 
