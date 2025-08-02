/**
 * @file adc_manager.cpp
 * @brief Implementazione del gestore per la lettura dei canali ADC
 */

#include "adc_manager.h"
#include "../core/debug_config.h"      // Sistema debug condizionale
#include "../core/config.h"
#include "../utils/debug_utils.h"

namespace ADCManager {

    // Variabili statiche per memorizzare gli ultimi valori letti
    static ADCValues lastValues = {};
    static bool initialized = false;
    
    // Mappiamo i canali ADC logici (0-4) ai pin fisici definiti in config.h
    const uint8_t ADC_PINS[NUM_ADC_CHANNELS] = {
        PIN_ADC_BATT,     // Canale 0: Tensione batteria (GPIO0)
        PIN_ADC_CURRENT,  // Canale 1: Corrente di carica/scarica (GPIO1)
        PIN_ADC_SOLAR,    // Canale 2: Tensione pannello solare (GPIO12)
        PIN_ADC_SUPERCAP, // Canale 3: Tensione supercondensatori (GPIO3)
        PIN_ADC_KEY       // Canale 4: Tensione pulsanti analogici (GPIO4)
    };
    
    // Nomi descrittivi per i canali ADC
    const char* ADC_CHANNEL_NAMES[NUM_ADC_CHANNELS] = {
        "Batteria",
        "Corrente",
        "Pannello Solare",
        "Supercondensatori",
        "Chiave"
    };

    // Variabile per il controllo della stampa dei valori ADC
    unsigned long lastPrintTime = 0;
    const unsigned long PRINT_INTERVAL_MS = 1000; // Stampa ogni secondo
    
    // Variabile per il debug della corrente
    static bool currentDebugEnabled = false;
    static unsigned long currentDebugInterval = 1000; // Intervallo predefinito per le stampe di debug (1 secondo)
    static unsigned long lastCurrentDebugTime = 0;    // Ultimo timestamp di stampa debug
    
    // Variabile per il controllo della stampa periodica dei valori ADC
    static bool printValuesEnabled = false;

    // Tabella di calibrazione corrente (vuota inizialmente, da popolarecon la calibrazione)
    static const CurrentCalibrationPoint CURRENT_CAL_TABLE[] = {
        {224, 0.0f},
        {225, 0.0f},
        {240, 0.5f},
        {255, 1.0f},
        {267, 1.5f},
        {272, 2.0f},
        {288, 2.5f},
        {299, 3.0f},
        {318, 4.0f}
    };
    static const uint8_t CURRENT_CAL_TABLE_SIZE = 9;  // Numero di punti nella tabella

    bool init() {
        if (initialized) {
            return true;
        }

        // Inizializziamo l'ADC con risoluzione a 12 bit
        analogReadResolution(ADC_RESOLUTION);
        
        // Leggiamo tutti i canali una volta per inizializzare
        readAllChannels(true);
        
        // Stampiamo i valori iniziali
        ADC_DEBUG_INFO("Inizializzazione ADC completata");
        printValues();
        
        initialized = true;
        return true;
    }

    uint16_t readChannel(uint8_t channel, bool applyCorrection) {
        // Verifica se il canale è valido
        if (channel >= NUM_ADC_CHANNELS) {
            return 0;
        }

        // *** FIX LETTURA ADC STABILIZZATA - SCARTA PRIMA LETTURA CORROTTA ***
        uint16_t rawValue;
        
        // PROBLEMA IDENTIFICATO: Prima lettura ADC sempre corrotta per supercap
        // SOLUZIONE AVANZATA: Multiple letture con media per stabilità massima
        if (channel == 3) { // PIN_ADC_SUPERCAP - canale critico
            // Prima lettura (scartata) - necessaria per stabilizzazione circuito
            analogRead(ADC_PINS[channel]);
            delayMicroseconds(200); // Aumentato tempo stabilizzazione
            
            // *** MIGLIORAMENTO: MEDIA SU 5 LETTURE ***
            uint32_t sum = 0;
            const int NUM_READINGS = 5;
            
            for (int i = 0; i < NUM_READINGS; i++) {
                sum += analogRead(ADC_PINS[channel]);
                delayMicroseconds(50); // Piccolo delay tra letture
            }
            
            rawValue = sum / NUM_READINGS; // Media aritmetica
            
            // Debug per verificare miglioramento stabilità
            static unsigned long last_debug = 0;
            if (millis() - last_debug > 5000) { // Ogni 5 secondi
                // Test variabilità
                std::vector<uint16_t> test_readings;
                for (int i = 0; i < 10; i++) {
                    test_readings.push_back(analogRead(ADC_PINS[channel]));
                    delayMicroseconds(50);
                }
                
                // Calcola deviazione standard
                float mean = 0;
                for (auto val : test_readings) mean += val;
                mean /= test_readings.size();
                
                float variance = 0;
                for (auto val : test_readings) variance += pow(val - mean, 2);
                variance /= test_readings.size();
                float std_dev = sqrt(variance);
                
                if(false) { Serial.printf("🔍 SUPERCAP ADC STABILITÀ: Media=%.1f, StdDev=%.2f, Valore=%.1f\n", 
                                   mean, std_dev, (float)rawValue); }
                last_debug = millis();
            }
        } else if (channel == 1 || channel == 2) { // Battery e Solar - anche critici
            // Media su 3 letture per canali importanti
            uint32_t sum = 0;
            const int NUM_READINGS = 3;
            
            for (int i = 0; i < NUM_READINGS; i++) {
                sum += analogRead(ADC_PINS[channel]);
                delayMicroseconds(30);
            }
            
            rawValue = sum / NUM_READINGS;
        } else {
            // Altri canali: lettura singola normale
            rawValue = analogRead(ADC_PINS[channel]);
        }
        
        // Memorizza il valore grezzo CORRETTO
        lastValues.raw[channel] = rawValue;
        
        // Calcola e memorizza la tensione
        float volts = (rawValue * ADC_REFERENCE) / ((1 << ADC_RESOLUTION) - 1);
        
        if (applyCorrection) {
            // Usa il fattore di calibrazione specifico per questo canale
            volts *= ADC_CALIBRATION_FACTORS[channel];
        }
        
        lastValues.voltage[channel] = volts;

        // Se è il canale della corrente (1), aggiorna anche il valore di corrente
        if (channel == 1) {
            float voltage_mv = volts * 1000.0f; // Converti in mV
            
            // Debug forzato per il canale di corrente se abilitato e se è passato abbastanza tempo
            unsigned long currentMillis = millis();
            bool shouldPrint = currentDebugEnabled && 
                              (currentMillis - lastCurrentDebugTime >= currentDebugInterval);
            
            if (shouldPrint || CORE_DEBUG_LEVEL > 0) {
                lastCurrentDebugTime = currentMillis; // Aggiorna il timestamp
                
                ADC_DEBUG_VERBOSE("=== DEBUG LETTURA CORRENTE ===");
                if(false) { Serial.printf("ADC Raw: %d\n", rawValue); }
                if(false) { Serial.printf("Tensione (V): %.3f\n", volts); }
                if(false) { Serial.printf("Tensione (mV): %.1f\n", voltage_mv); }
                if(false) { Serial.printf("Fattore calibrazione: %.3f\n", ADC_CALIBRATION_FACTORS[channel]); }
                if(false) { Serial.printf("Offset (mV): %.1f\n", CURRENT_MONITOR_OFFSET_MV); }
                if(false) { Serial.printf("Slope (mV/A): %.2f\n", CURRENT_MONITOR_SLOPE); }
                if(false) { Serial.printf("Valore atteso (mV) per 1A: %.1f\n", CURRENT_MONITOR_OFFSET_MV + CURRENT_MONITOR_SLOPE); }
                if(false) { Serial.printf("ADC:%d mV:%.1f Amp:%.1f\n", rawValue, voltage_mv, lastValues.current); }
            }
            
            // Usa la nuova formula diretta per calcolare la corrente
            lastValues.current = convertRawADCToCurrentAmpere(rawValue);
            
            if (shouldPrint || CORE_DEBUG_LEVEL > 0) {
                if(false) { Serial.printf("Corrente (A) via formula vecchia: %.2f\n", convertToCurrentAmpere(voltage_mv)); }
                if(false) { Serial.printf("Corrente (A) via formula diretta: %.2f\n", lastValues.current); }
                if(false) { Serial.printf("Valore ADC atteso per 1A: %d\n", 314); }
                ADC_DEBUG_VERBOSE("============================");
            }
        }
        
        // Restituisci il valore richiesto
        return rawValue;
    }

    float readVoltage(uint8_t channel, bool applyCorrection) {
        // Leggi il canale per aggiornare i valori
        readChannel(channel, applyCorrection);
        
        // Restituisci la tensione calcolata
        return lastValues.voltage[channel];
    }

    float convertToCurrentAmpere(float voltage_mv) {
        // Applica la formula di conversione basata sulla tabella fornita
        // Iout = (ADC_mV - 230) / 23
        float current = (voltage_mv - CURRENT_MONITOR_OFFSET_MV) / CURRENT_MONITOR_SLOPE;
        
        // Limita il risultato a valori positivi
        if (current < 0.0f) {
            current = 0.0f;
        }
        
        return current;
    }

    float readCurrentAmpere() {
        // Leggi il canale della corrente (1) e converti in Ampere
        uint16_t rawValue = readChannel(1, true);
        
        // *** DEBUG FORZATO PROBLEMA CORRENTE ZERO ***
        Serial.println("=== DEBUG CRITICO SENSORE CORRENTE ===");
        if(false) { Serial.println("Raw ADC corrente: " + String(rawValue)); }
        if(false) { Serial.println("Pin utilizzato: " + String(PIN_ADC_CURRENT)); }
        if(false) { Serial.println("Tensione calcolata: " + String((rawValue * 3.3f) / 4095.0f, 4) + "V"); }
        if(false) { Serial.println("Tensione attesa 0A: ~0.180V (ADC ~224)"); }
        if(false) { Serial.println("Tensione attesa 1A: ~0.250V (ADC ~314)"); }
        
        // Test lettura multipla per verificare stabilità
        uint16_t test1 = analogRead(PIN_ADC_CURRENT);
        delay(10);
        uint16_t test2 = analogRead(PIN_ADC_CURRENT);
        delay(10);
        uint16_t test3 = analogRead(PIN_ADC_CURRENT);
        
        if(false) { Serial.println("Test letture multiple:"); }
        if(false) { Serial.println("  Test1: " + String(test1) + " (" + String((test1 * 3.3f) / 4095.0f, 4) + "V)"); }
        if(false) { Serial.println("  Test2: " + String(test2) + " (" + String((test2 * 3.3f) / 4095.0f, 4) + "V)"); }
        if(false) { Serial.println("  Test3: " + String(test3) + " (" + String((test3 * 3.3f) / 4095.0f, 4) + "V)"); }
        
        if (rawValue < 10) {
            Serial.println("⚠️ PROBLEMA HARDWARE: ADC quasi a zero!");
            if(false) { Serial.println("   Possibili cause:"); }
            if(false) { Serial.println("   1. Sensore di corrente scollegato"); }
            if(false) { Serial.println("   2. Pin ADC1 (GPIO1) danneggiato"); }
            if(false) { Serial.println("   3. Massa comune non collegata"); }
            if(false) { Serial.println("   4. Alimentazione sensore mancante"); }
        }
        if(false) { Serial.println("====================================="); }
        
        if(false) { Serial.print("RawValue Current: "); }
        if(false) { Serial.println(rawValue); }
        return convertRawADCToCurrentAmpere(rawValue);
    }

    float getLastCurrent() {
        return lastValues.current;
    }

    ADCValues readAllChannels(bool applyCorrection) {
        // Leggi tutti i canali
        for (uint8_t i = 0; i < NUM_ADC_CHANNELS; i++) {
            readChannel(i, applyCorrection);
        }
        
        // *** LOG TRACCIAMENTO: ADC RAW → VOLTAGE CONVERSION ***
        // Traccia solo canali critici per il debug del display
        if (lastValues.raw[0] != 0 || lastValues.raw[3] != 0) {  // Solo se ci sono letture valide
            ADC_DEBUG_INFO("🔍 ADC MANAGER: Conversione Raw→Voltage completata:");
            ADC_DEBUG_INFO("   ADC[0] BATT/C: RAW=" + String(lastValues.raw[0]) + " → " + String(lastValues.voltage[0], 3) + "V");
            ADC_DEBUG_INFO("   ADC[3] SUPERCAP/SC: RAW=" + String(lastValues.raw[3]) + " → " + String(lastValues.voltage[3], 3) + "V");
            ADC_DEBUG_INFO("   Corrente: " + String(lastValues.current, 3) + "A");
            ADC_DEBUG_INFO("   → PROSSIMO: SensorCache.updateFromADC()");
        }
        
        return lastValues;
    }

    uint16_t getLastRawValue(uint8_t channel) {
        if (channel >= NUM_ADC_CHANNELS) {
            return 0;
        }
        return lastValues.raw[channel];
    }

    float getLastVoltage(uint8_t channel) {
        if (channel >= NUM_ADC_CHANNELS) {
            return 0.0f;
        }
        return lastValues.voltage[channel];
    }

    void printValues() {
        ADC_DEBUG_INFO("Valori ADC aggiornati");
        
        // Mostra solo i valori principali in formato compatto
        ADC_DEBUG_INFO("Batteria: " + String(lastValues.voltage[0], 1) + "V | Corrente: " + 
                      String(lastValues.current, 1) + "A | Pannello: " + 
                      String(lastValues.voltage[2], 1) + "V | SuperCap: " + 
                      String(lastValues.voltage[3], 1) + "V");
    }

    void update() {
        // Aggiorna i valori ADC
        readAllChannels(true);  // Legge tutti i canali con correzione
        
        // Stampa i valori ogni secondo, ma solo se la stampa è abilitata
        unsigned long currentTime = millis();
        if(printValuesEnabled && currentTime - lastPrintTime >= PRINT_INTERVAL_MS) {
            printValues();
            lastPrintTime = currentTime;
        }
    }

    /**
     * @brief Attiva/disattiva il debug dettagliato del canale di corrente
     * 
     * @param enabled Se true, attiva il debug dettagliato
     * @param interval_ms Intervallo in millisecondi tra le stampe di debug
     */
    void enableCurrentDebug(bool enabled, unsigned long interval_ms) {
        currentDebugEnabled = enabled;
        
        // Aggiorna l'intervallo se specificato un valore diverso da zero
        if (interval_ms > 0) {
            currentDebugInterval = interval_ms;
        }
        
        // Reset del timestamp per evitare attese iniziali
        lastCurrentDebugTime = 0;
        
        if (enabled) {
            ADC_DEBUG_INFO("Debug corrente attivato. Intervallo stampe: " + String(currentDebugInterval) + " ms");
        } else {
            ADC_DEBUG_INFO("Debug corrente disattivato");
        }
    }
    
    /**
     * @brief Attiva/disattiva la stampa periodica dei valori ADC
     * 
     * @param enabled Se true, attiva la stampa periodica
     */
    void enablePrintValues(bool enabled) {
        printValuesEnabled = enabled;
        ADC_DEBUG_INFO("Stampa periodica valori ADC " + String(enabled ? "ATTIVATA" : "DISATTIVATA"));
    }

    /**
     * @brief Funzione dedicata al debug del sensore di corrente
     * 
     * Effettua più letture consecutive del sensore di corrente
     * e stampa valori dettagliati utili per il debug.
     * 
     * @param numReadings Numero di letture da effettuare
     */
    void debugCurrentSensor(uint8_t numReadings) {
        if(false) { Serial.println(F("DEBUG CORRENTE")); }
        
        // Salva lo stato attuale del debug
        bool prevDebug = currentDebugEnabled;
        currentDebugEnabled = true;
        
        // Effettua più letture consecutive
        for (uint8_t i = 0; i < numReadings; i++) {
            if(false) { Serial.print(F("Lettura #")); }
            if(false) { Serial.print(i+1); }
            if(false) { Serial.print(F(": ")); }
            readChannel(1, true);
            delay(100); // Pausa tra una lettura e l'altra
        }
        
        // Ripristina lo stato del debug
        currentDebugEnabled = prevDebug;
    }

    /**
     * @brief Interpola il valore di corrente da un valore ADC usando la tabella di calibrazione
     * 
     * @param adcValue Valore ADC grezzo
     * @return Corrente in Ampere, interpolata dalla tabella
     */
    float interpolateCurrentFromADC(uint16_t adcValue) {
        // Controllo se il valore ADC è fuori range
        if (adcValue <= CURRENT_CAL_TABLE[0].adcValue) {
            return CURRENT_CAL_TABLE[0].current;
        }
        
        if (adcValue >= CURRENT_CAL_TABLE[CURRENT_CAL_TABLE_SIZE - 1].adcValue) {
            return CURRENT_CAL_TABLE[CURRENT_CAL_TABLE_SIZE - 1].current;
        }
        
        // Cerca l'intervallo che contiene il valore ADC
        uint8_t idx = 0;
        while (idx < CURRENT_CAL_TABLE_SIZE - 1 && adcValue > CURRENT_CAL_TABLE[idx + 1].adcValue) {
            idx++;
        }
        
        // Interpolazione lineare tra i due punti
        float x0 = CURRENT_CAL_TABLE[idx].adcValue;
        float y0 = CURRENT_CAL_TABLE[idx].current;
        float x1 = CURRENT_CAL_TABLE[idx + 1].adcValue;
        float y1 = CURRENT_CAL_TABLE[idx + 1].current;
        
        // Formula: y = y0 + (x - x0) * (y1 - y0) / (x1 - x0)
        return y0 + (adcValue - x0) * (y1 - y0) / (x1 - x0);
    }

    /**
     * @brief Calcola la corrente utilizzando la formula di regressione lineare dalla calibrazione
     * 
     * @param adcValue Valore ADC grezzo
     * @return Corrente in Ampere, calcolata con la formula di regressione
     */
    float calculateCurrentFromRegression(uint16_t adcValue) {
        // *** CORREZIONE FORMULA BASATA SU DATASHEET i7C ***
        // Dal datasheet: 0A=230mV, 20A=690mV
        // Slope: (690-230)/(20-0) = 23mV/A
        // Offset: 230mV per 0A
        
        // Converte ADC raw in millivolt
        float voltage_mV = (adcValue * ADC_REFERENCE * 1000.0f) / ((1 << ADC_RESOLUTION) - 1);
        
        // Formula corretta dal datasheet i7C:
        // corrente = (tension_mV - 230mV) / 23mV/A
        float current = (voltage_mV - 230.0f) / 23.0f;
        
        // Limitiamo i valori negativi a 0
        if (current < 0.0f) {
            current = 0.0f;
        }
        
        // Limitiamo anche il massimo a 20A (range del sensore)
        if (current > 20.0f) {
            current = 20.0f;
        }
        
        return current;
    }

    /**
     * @brief Converte direttamente il valore ADC grezzo in Ampere
     * 
     * @param rawAdc Valore ADC grezzo (0-4095)
     * @return Corrente in Ampere
     */
    float convertRawADCToCurrentAmpere(uint16_t rawAdc) {
        // Conversione del valore ADC grezzo in millivolt (per debug)
        float voltage_mV = (rawAdc * ADC_REFERENCE * 1000.0f) / ((1 << ADC_RESOLUTION) - 1);
        
        // Usa la formula di regressione lineare per calcolare la corrente (più stabile)
        float current = calculateCurrentFromRegression(rawAdc);
        
        // DEBUG TEMPORANEO: Abilitato per verificare il problema del pin flottante
        if (false) { // Disabilitato per performance 
            static unsigned long lastDebugTime = 0;
            if (millis() - lastDebugTime > 2000) { // Ogni 2 secondi
                lastDebugTime = millis();
                Serial.println("=== DEBUG CRITICO SENSORE CORRENTE ===");
                Serial.printf("ADC Raw: %d (su 4095 max)\n", rawAdc);
                Serial.printf("Tensione GPIO1: %.1f mV\n", voltage_mV);
                Serial.printf("Corrente calcolata: %.2f A\n", current);

                if (rawAdc < 100) {
                    Serial.println("⚠️ PROBLEMA HARDWARE: ADC quasi a zero!");
                    Serial.println("   Cause: Pin flottante, sensore scollegato o non alimentato.");
                } else if (rawAdc > 4000) {
                    Serial.println("⚠️ PROBLEMA HARDWARE: ADC al massimo!");
                    Serial.println("   Cause: Cortocircuito, reference errata.");
                } else {
                    Serial.println("✅ ADC in range normale.");
                }
                Serial.println("======================================");
            }
        }
        
        return current;
    }

    /**
     * @brief Procedura interattiva di calibrazione del sensore di corrente
     * 
     * Guida l'utente attraverso un processo di calibrazione via terminale seriale
     * che crea una tabella di riferimento per la conversione corrente-tensione.
     * La tabella mappa direttamente valori ADC a correnti misurate.
     * 
     * @return true se la calibrazione è stata completata con successo
     */
    bool calibrateCurrentSensor() {
        if(false) { Serial.println("\n\n=============================================="); }
        if(false) { Serial.println("  CALIBRAZIONE SENSORE DI CORRENTE"); }
        if(false) { Serial.println("=============================================="); }
        if(false) { Serial.println("Questa procedura creerà una tabella di calibrazione"); }
        if(false) { Serial.println("che mapperà direttamente valori ADC a correnti effettive."); }
        if(false) { Serial.println(""); }
        if(false) { Serial.println("Istruzioni:"); }
        if(false) { Serial.println("1. Per ogni punto, imposta il carico al valore indicato"); }
        if(false) { Serial.println("2. Premi ENTER quando il carico è stabilizzato"); }
        if(false) { Serial.println("3. Il sistema leggerà il valore ADC e lo associerà al valore di corrente"); }
        if(false) { Serial.println("4. Alla fine verrà creata una tabella di calibrazione"); }
        if(false) { Serial.println(""); }
        
        // Array per memorizzare i punti di calibrazione
        CurrentCalibrationPoint calPoints[MAX_CURRENT_CAL_POINTS];
        uint8_t numPoints = 0;
        
        // Punti di calibrazione predefiniti (in Ampere)
        const float calibrationTargets[MAX_CURRENT_CAL_POINTS] = {0.0, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 4.0};
        bool calibrationAborted = false;
        
        // Acquisizione dei punti di calibrazione
        for (uint8_t i = 0; i < MAX_CURRENT_CAL_POINTS && !calibrationAborted; i++) {
            if(false) { Serial.print("\n--- Punto di calibrazione "); }
            if(false) { Serial.print(i + 1); }
            if(false) { Serial.print("/"); }
            if(false) { Serial.print(MAX_CURRENT_CAL_POINTS); }
            if(false) { Serial.println(" ---"); }
            
            if(false) { Serial.print("Imposta il carico a "); }
            if(false) { Serial.print(calibrationTargets[i], 1); }
            if(false) { Serial.println("A"); }
            if(false) { Serial.println("Premi ENTER quando il carico è stabilizzato"); }
            
            // Attendi Enter dall'utente per confermare che il carico è impostato
            bool skipPoint = false;
            while (true) {
                if (Serial.available()) {
                    char c = Serial.read();
                    if (c == '\n' || c == '\r' || c == 'S' || c == 's') {
                        break;  // Prosegui con la misurazione
                    } else if (c == 'X' || c == 'x') {
                        if(false) { Serial.println("\nPunto saltato."); }
                        skipPoint = true;
                        break;
                    } else if (c == 'Q' || c == 'q') {
                        if(false) { Serial.println("\nCalibrazione interrotta dall'utente."); }
                        calibrationAborted = true;
                        break;
                    }
                }
                delay(10);
            }
            
            if (skipPoint || calibrationAborted) {
                continue;
            }
            
            // Misura il valore ADC grezzo (media di più letture)
            const uint8_t numReadings = 20;
            uint32_t adcSum = 0;
            
            if(false) { Serial.println("\nAcquisizione letture ADC..."); }
            for (uint8_t j = 0; j < numReadings; j++) {
                uint16_t raw = analogRead(ADC_PINS[1]); // PIN_ADC_CURRENT
                adcSum += raw;
                delay(50);
            }
            
            uint16_t adcAvg = adcSum / numReadings;
            float voltage_mV = (adcAvg * ADC_REFERENCE * 1000.0f) / ((1 << ADC_RESOLUTION) - 1);
            
            if(false) { Serial.print("Valore ADC grezzo medio: "); }
            if(false) { Serial.println(adcAvg); }
            if(false) { Serial.print("Tensione calcolata: "); }
            if(false) { Serial.print(voltage_mV, 2); }
            if(false) { Serial.println(" mV"); }
            
            // Usa il valore target predefinito come corrente effettiva
            float actualCurrent = calibrationTargets[i];
            
            // Salva i dati nel punto di calibrazione
            calPoints[numPoints].adcValue = adcAvg;
            calPoints[numPoints].current = actualCurrent;
            numPoints++;
            
            if(false) { Serial.print("Punto di calibrazione registrato: ADC="); }
            if(false) { Serial.print(adcAvg); }
            if(false) { Serial.print(" → "); }
            if(false) { Serial.print(actualCurrent, 1); }
            if(false) { Serial.println("A"); }
        }
        
        // Verifica se abbiamo abbastanza punti per la calibrazione
        if (numPoints < 2) {
            if(false) { Serial.println("\nDati insufficienti per la calibrazione. Serve almeno 2 punti."); }
            return false;
        }
        
        // Ordina i punti per valore ADC crescente
        for (uint8_t i = 0; i < numPoints - 1; i++) {
            for (uint8_t j = i + 1; j < numPoints; j++) {
                if (calPoints[i].adcValue > calPoints[j].adcValue) {
                    // Scambia i punti
                    CurrentCalibrationPoint temp = calPoints[i];
                    calPoints[i] = calPoints[j];
                    calPoints[j] = temp;
                }
            }
        }
        
        // Visualizza la tabella di calibrazione completa
        if(false) { Serial.println("\n=== TABELLA DI CALIBRAZIONE CORRENTE ==="); }
        if(false) { Serial.println("// Tabella di mappatura ADC → Corrente (A)"); }
        if(false) { Serial.println("static const CurrentCalibrationPoint CURRENT_CAL_TABLE[] = {"); }
        for (uint8_t i = 0; i < numPoints; i++) {
            if(false) { Serial.print("    {"); }
            if(false) { Serial.print(calPoints[i].adcValue); }
            if(false) { Serial.print(", "); }
            if(false) { Serial.print(calPoints[i].current, 1); }
            if(false) { Serial.print("f}"); }
            if (i < numPoints - 1) {
                if(false) { Serial.println(","); }
            } else {
                if(false) { Serial.println(""); }
            }
        }
        if(false) { Serial.println("};"); }
        if(false) { Serial.println("static const uint8_t CURRENT_CAL_TABLE_SIZE = "); }
        if(false) { Serial.print(numPoints); }
        if(false) { Serial.println(";"); }
        
        // Calcola anche una regressione lineare (pendenza e offset)
        float sumX = 0, sumY = 0, sumXY = 0, sumX2 = 0;
        for (uint8_t i = 0; i < numPoints; i++) {
            sumX += calPoints[i].adcValue;
            sumY += calPoints[i].current;
            sumXY += calPoints[i].adcValue * calPoints[i].current;
            sumX2 += calPoints[i].adcValue * calPoints[i].adcValue;
        }
        
        float slope = (numPoints * sumXY - sumX * sumY) / (numPoints * sumX2 - sumX * sumX);
        float offset = (sumY - slope * sumX) / numPoints;
        
        if(false) { Serial.println("\n=== FORMULA DI REGRESSIONE LINEARE ==="); }
        if(false) { Serial.print("corrente = "); }
        if(false) { Serial.print(slope, 6); }
        if(false) { Serial.print(" * ADC_raw + ("); }
        if(false) { Serial.print(offset, 6); }
        if(false) { Serial.println(")"); }
        if(false) { Serial.println("Formula alternativa:"); }
        if(false) { Serial.print("corrente = (ADC_raw * "); }
        if(false) { Serial.print(slope * ((1 << ADC_RESOLUTION) - 1) / ADC_REFERENCE / 1000.0f, 6); }
        if(false) { Serial.print(" - "); }
        if(false) { Serial.print(-offset, 6); }
        if(false) { Serial.println(")"); }
        
        // Testa l'interpolazione con valori intermedi
        if(false) { Serial.println("\n=== TEST INTERPOLAZIONE ==="); }
        if(false) { Serial.println("ADC\tCorrente (A)\tFormula"); }
        if(false) { Serial.println("-------------------------------"); }
        
        uint16_t minAdc = calPoints[0].adcValue;
        uint16_t maxAdc = calPoints[numPoints - 1].adcValue;
        uint16_t step = (maxAdc - minAdc) / 10;
        if (step < 1) step = 1;
        
        for (uint16_t testAdc = minAdc; testAdc <= maxAdc; testAdc += step) {
            // Calcola con interpolazione
            float currentInterp = interpolateCurrentFromADC(testAdc);
            
            // Calcola con formula lineare
            float currentFormula = slope * testAdc + offset;
            
            if(false) { Serial.print(testAdc); }
            if(false) { Serial.print("\t"); }
            if(false) { Serial.print(currentInterp, 2); }
            if(false) { Serial.print("\t\t"); }
            if(false) { Serial.println(currentFormula, 2); }
        }
        
        if(false) { Serial.println("\n=== RISULTATI CALIBRAZIONE ==="); }
        if(false) { Serial.println("Per utilizzare questa tabella di calibrazione:"); }
        if(false) { Serial.println("1. Copia la tabella CURRENT_CAL_TABLE in src/hardware/adc_manager.cpp"); }
        if(false) { Serial.println("2. La funzione interpolateCurrentFromADC() è già implementata"); }
        if(false) { Serial.println("3. In alternativa, puoi usare la formula di regressione lineare"); }
        
        if(false) { Serial.println("\nCalibrazione completata!"); }
        return true;
    }

    void startCalibration() {
        // ... existing code ...
    }

} 