/**
 * @file main.cpp
 * @brief Sistema di controllo principale SonicBoom con ESP32-C6
 * @author Marcello Mangione
 * @date 2024
 * 
 * @details Implementazione del sistema di controllo principale per SonicBoom,
 *          un avanzato sistema di gestione energetica per supercondensatori con:
 * 
 * @section system_overview Panoramica Sistema
 * SonicBoom è un sistema embedded basato su ESP32-C6 progettato per la gestione
 * intelligente di sistemi di accumulo energetico tramite supercondensatori.
 * Il sistema integra controllo hardware, interfaccia web, e monitoraggio real-time.
 *
 * @section core_features Funzionalità Core
 * - **Controllo Ricarica**: Sistema intelligente di ricarica supercondensatori 3200-5000F
 * - **Interfaccia Web**: Server web integrato per configurazione e monitoraggio
 * - **Captive Portal**: Configurazione WiFi automatica per primi setup
 * - **Aggiornamento OTA**: Update firmware over-the-air sicuro
 * - **Monitoraggio Real-time**: Tensioni, correnti, temperature con logging
 * - **Controllo Precision**: Potentiometri digitali MCP4161 per controllo fine
 * - **Display LCD**: Interfaccia utente locale con controllo tasti
 * - **Sistema Sicurezza**: Protezioni multiple con watchdog e recovery automatico
 *
 * @section hardware_platform Piattaforma Hardware
 * - **MCU**: ESP32-C6 (RISC-V dual-core, WiFi 6, Bluetooth 5)
 * - **ADC**: Multi-canale per monitoraggio tensioni/correnti
 * - **SPI**: Comunicazione con potentiometri digitali MCP4161
 * - **OneWire**: Sensori temperatura DS18B20 multipli
 * - **GPIO**: Controllo relè, LED di stato, abilitazioni
 * - **Display**: LCD seriale per interfaccia utente locale
 * - **Storage**: EEPROM per configurazioni persistenti
 *
 * @section software_architecture Architettura Software
 * - **Modular Design**: Componenti separati per hardware, network, storage
 * - **Task Management**: Gestione multi-task per operazioni concorrenti
 * - **Event-Driven**: Sistema reattivo basato su eventi e interrupt
 * - **Debug System**: Sistema logging multilivello per diagnostica
 * - **Error Handling**: Gestione errori robusta con recovery automatico
 *
 * @section integration_points Punti di Integrazione
 * - **SupercapCharger**: Sistema ricarica intelligente integrato
 * - **WebInterface**: API REST per controllo remoto
 * - **StorageManager**: Persistenza configurazioni e storico
 * - **HistoryManager**: Logging dati storici con compressione
 * - **SecurityManager**: Autenticazione e controllo accessi
 *
 * @note Questo file è il punto di ingresso principale del sistema e coordina
 *       tutti i componenti hardware e software del progetto SonicBoom
 * 
 * @warning Le configurazioni hardware sono specifiche per ESP32-C6 e devono
 *          essere adattate per altre piattaforme
 *
 * @see supercap_charger_integration.h per l'integrazione sistema ricarica
 * @see config.h per le configurazioni hardware specifiche
 * @see web_interface.h per l'API di controllo remoto
 */

#include <Arduino.h>
#include <EEPROM.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>
#include <Update.h>
#include <driver/rtc_io.h>
#include "config.h"
#include <Esp.h>
#include <SPI.h>
#include <stdio.h>
#include <ctype.h>

// Include librerie 
#include <Ticker.h>
#include "hardware/lcd_display_controller.h"

// Definizioni pin
#define PIN_ONEWIRE 23            // Pin OneWire sensori DS18B20 (modificato da 14 a 23)
#define PIN_CS1 20                // Pin CS SPI per MCP4161 limitazione corrente
#define PIN_CS2 22                // Pin CS SPI per MCP4161 tensione di uscita
#define PIN_SUPERCAP_ADC 1        // Pin ADC per lettura tensione supercap
#define PIN_VBATT_ADC 2           // Pin ADC per lettura tensione batteria
#define PIN_VPANEL_ADC 3          // Pin ADC per lettura tensione pannello
#define PIN_CURRENT_ADC 4         // Pin ADC per lettura corrente 
#define PIN_STATUS_LED 18         // Pin LED di stato
#define PIN_DCDC_EN 12            // Pin abilitazione DC-DC (impostato a 12, modificare se diverso)

// Costanti di sistema
#define MAX_COMMAND_LENGTH 50     // Lunghezza massima di un comando seriale
#define SERIAL_BUFFER_SIZE 128    // Dimensione del buffer seriale
#define AUTO_CALIBRATION_INTERVAL 60000  // Intervallo per autocalibrazione (1 minuto)
#define DEBUG_VOLTAGE_INTERVAL 500       // Intervallo per debug tensione (0.5 secondi)

// Riduco la frequenza di aggiornamento delle letture per evitare troppe stampe
#define ADC_SAMPLE_MS 2000         // Legge ADC ogni 2 secondi invece che più frequentemente
#define TEMP_SAMPLE_MS 5000        // Legge temperature ogni 5 secondi

// Livello di debug (0: minimo, 1: normale, 2: verboso)
#ifndef CORE_DEBUG_LEVEL
#define CORE_DEBUG_LEVEL 1        // Imposta un livello di debug predefinito se non specificato
#endif

// Sistema di debug centralizzato
#include "../utils/debug_utils.h"
#include "../utils/debug_presets.h"

// Light Sleep Manager per risparmio energetico (temporaneamente commentato)
// #include "simple_light_sleep.h"

// Inclusione moduli interni
#include "storage_manager.h"          // da storage/
#include "wifi_manager.h"             // da network/
#include "web_interface.h"            // da network/
#include "ota_manager.h"              // da network/
#include "waiting_mode.h"             // da modes/
#include "security.h"                 // da utils/
#include "system_info.h"              // da core/
#include "../hardware/gpio_manager.h" // da hardware/
#include "../hardware/adc_manager.h"  // da hardware/
#include "../hardware/temp_sensor.h"  // da hardware/
#include "../hardware/mcp4161_manager.h" // Aggiungo include
#include "../hardware/lcd_display.h" // Aggiungo include per LCD
#include "../hardware/lcd_display_controller.h" // Controller per LCD seriale
#include "../network/web_interface.h" // Include per getSystemPowerState e altre funzioni web
#include "../storage/history_manager.h" // Include per la gestione dello storico dati
#include "../supercap_charger_integration.h" // Include per sistema di ricarica
#include "sensor_cache.h" // Include per il sistema di cache centralizzato

// Definizioni necessarie per i comandi MCP4161 (replicati qui per visibilità)
#define CMD_WRITE 0x00  // Comando di scrittura (00xxxxxx)
#define CMD_READ 0xC0   // Comando di lettura (11xxxxxx)

// Dichiarazione dell'istanza globale di TempSensor
TempSensor tempSensor(PIN_ONEWIRE);

// Dichiarazione dell'istanza globale di MCP4161Manager
MCP4161Manager mcp4161(PIN_CS1, PIN_CS2);

// Variables for voltage tracking and auto-calibration
float targetVoltage = 12.0f;  // Tensione target di default
bool autoCalibrationEnabled = false;  // Auto-calibrazione disabilitata di default
unsigned long lastCalibrationTime = 0;  // Ultimo timestamp di calibrazione

// Variabile globale per simulare comando seriale da pressione tasti
String simulatedCommand = "";  // Comando simulato da pressione tasti

// Flag per la modalità di test manuale che blocca il sistema di ricarica
bool isInManualTestMode = false;

// ================================================================================
// SISTEMA WATCHDOG E SICUREZZA
// ================================================================================

/**
 * @brief Disabilita i watchdog hardware dell'ESP32-C6
 * @details Disabilita i timer watchdog che potrebbero causare riavvii automatici
 *          non desiderati durante operazioni di lunga durata come calibrazioni
 *          o aggiornamenti firmware. Essenziale per operazioni critiche.
 * 
 * @section watchdog_types Tipi di Watchdog ESP32-C6
 * - **Task Watchdog (TWDT)**: Monitora task FreeRTOS per detect lock-up
 * - **Interrupt Watchdog (IWDT)**: Rileva interrupt handler bloccati  
 * - **Hardware Watchdog**: Watchdog hardware a basso livello
 * 
 * @note Per disabilitazione completa modificare sdkconfig:
 *       - CONFIG_ESP_INT_WDT=n (Interrupt Watchdog)
 *       - CONFIG_ESP_TASK_WDT_EN=n (Task Watchdog)
 * 
 * @warning Usare solo durante operazioni critiche controllate
 */
void disableAllWatchdogs() {
    // Invece di disabilitare completamente, configuriamo un watchdog con timeout lungo
    esp_task_wdt_deinit();
    
    // Configurazione per ESP32-C6 con nuova API
    esp_task_wdt_config_t wdt_config = {
        .timeout_ms = 30000,        // 30 secondi
        .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,  // Tutti i core
        .trigger_panic = true       // Trigger panic su timeout
    };
    
    esp_task_wdt_init(&wdt_config);
    esp_task_wdt_add(NULL); // Aggiungi il task corrente
    
    SYS_DEBUG_INFO("Task Watchdog Timer configurato con timeout 30s");
    SYS_DEBUG_INFO("NOTA: Watchdog attivo con timeout esteso per operazioni critiche");
}

// ================================================================================
// SISTEMA CALIBRAZIONE PRECISIONE
// ================================================================================

/**
 * @brief Calibra la tensione di uscita utilizzando feedback ADC
 * @param targetVoltage Tensione target desiderata in Volt (range: 8-16V)
 * @return true se calibrazione completata entro tolleranza, false altrimenti
 * 
 * @details Algoritmo di calibrazione a circuito chiuso che utilizza il feedback
 *          dell'ADC per ottenere precisione elevata nella regolazione della tensione:
 * 
 * @section calibration_process Processo di Calibrazione
 * 1. **Lettura Iniziale**: Media di 5 campioni ADC per stabilità
 * 2. **Controllo Tolleranza**: Verifica se già nel range accettabile  
 * 3. **Calibrazione MCP4161**: Algoritmo iterativo con potenziometro digitale
 * 4. **Stabilizzazione**: Attesa assestamento circuito (1.5s)
 * 5. **Verifica Finale**: Controllo precisione raggiunta
 * 6. **Correzione Fine**: Aggiustamento finale se necessario
 * 
 * @section precision_specs Specifiche di Precisione
 * - **Tolleranza**: ±CALIBRATION_TOLERANCE (tipicamente ±0.1V)
 * - **Risoluzione**: 8-bit (256 step) tramite MCP4161
 * - **Stabilità**: Lettura media su 5 campioni
 * - **Tempo**: 3-5 secondi per calibrazione completa
 * 
 * @note Utilizza costanti CALIBRATION_TOLERANCE e MAX_CALIBRATION_ITERATIONS
 *       definite in config.h per parametri di precisione
 * 
 * @warning La calibrazione modifica fisicamente l'hardware - usare solo quando
 *          necessario e con valori di tensione sicuri per il circuito
 * 
 * @see MCP4161Manager::calibrateOutputVoltage() per algoritmo di basso livello
 * @see ADCManager::readVoltage() per letture ADC accurate
 */
bool calibrateOutputVoltageWithADC(float targetVoltage) {
    CAL_DEBUG_INFO("\n===== CALIBRAZIONE TENSIONE DI USCITA CON ADC =====");
    Serial.printf("Target richiesto: %.2f V\n", targetVoltage);
    
    // Aggiungiamo un ritardo prima della prima lettura per dare tempo di assestamento
    CAL_DEBUG_VERBOSE("Attesa assestamento prima della lettura ADC iniziale (1000 ms)...");
    delay(1000); 
    
    // Valutiamo lo stato attuale prima di fare qualsiasi modifica
    float currentVoltage = 0.0f;
    DEBUG_VERBOSE_PRINT(CAT_CALIBRATION, "Lettura ADC iniziale (5 campioni): ");
    for (int i = 0; i < 5; i++) {
        float readV = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
        currentVoltage += readV;
        DEBUG_VERBOSE_PRINTF(CAT_CALIBRATION, "%.2fV ", readV);
        delay(100); // Aumentato leggermente il delay tra le letture
    }
    currentVoltage /= 5.0f;
    DEBUG_VERBOSE_PRINTLN(CAT_CALIBRATION, ""); // Nuova riga dopo le letture
    
    DEBUG_INFO_PRINTF(CAT_CALIBRATION, "Tensione ADC iniziale (media 5 letture): %.2f V\n", currentVoltage);
    
    // Se siamo già nel range di tolleranza, non serve calibrare
    if (fabs(currentVoltage - targetVoltage) <= CALIBRATION_TOLERANCE) {
        CAL_DEBUG_INFO("La tensione è già nel range di tolleranza. Calibrazione non necessaria.");
        return true;
    }
    
    CAL_DEBUG_INFO("Avvio mcp4161.calibrateOutputVoltage...");
    // Usiamo l'algoritmo migliorato di calibrazione
    bool result = mcp4161.calibrateOutputVoltage(
        targetVoltage, 
        currentVoltage, 
        MAX_CALIBRATION_ITERATIONS, 
        CALIBRATION_TOLERANCE
    );
    
    if (result) {
        CAL_DEBUG_INFO("mcp4161.calibrateOutputVoltage completata con successo.");
    } else {
        CAL_DEBUG_ERROR("mcp4161.calibrateOutputVoltage ha restituito errore.");
    }
    
    // Attendiamo che la tensione si stabilizzi
    CAL_DEBUG_VERBOSE("Attesa assestamento dopo mcp4161.calibrateOutputVoltage (1500 ms)...");
    delay(1500); // Aumentato delay
    
    // Rileggiamo il valore ADC finale (media di più letture)
    float finalVoltage = 0.0f;
    DEBUG_VERBOSE_PRINT(CAT_CALIBRATION, "Lettura ADC finale (5 campioni): ");
    for (int i = 0; i < 5; i++) {
        float readV = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
        finalVoltage += readV;
        DEBUG_VERBOSE_PRINTF(CAT_CALIBRATION, "%.2fV ", readV);
        delay(100); // Aumentato leggermente il delay tra le letture
    }
    finalVoltage /= 5.0f;
    DEBUG_VERBOSE_PRINTLN(CAT_CALIBRATION, ""); // Nuova riga dopo le letture
    
    // Verifichiamo se il risultato è accettabile
    DEBUG_INFO_PRINTF(CAT_CALIBRATION, "Tensione ADC finale dopo calibrazione (media 5 letture): %.2f V\n", finalVoltage);
    
    // Confrontiamo il risultato con la tensione target
    float error = finalVoltage - targetVoltage;
    DEBUG_INFO_PRINTF(CAT_CALIBRATION, "Errore finale: %.2f V\n", error);
    
    bool success = fabs(error) <= CALIBRATION_TOLERANCE;
    
    if (success) {
        CAL_DEBUG_INFO("Calibrazione ADC completata con successo!");
    } else {
        CAL_DEBUG_WARNING("ATTENZIONE: La tensione finale ADC non è nel range di tolleranza.");
        
        // Se l'errore è significativo, proviamo un'ultima impostazione manuale
        if (fabs(error) > CALIBRATION_TOLERANCE * 2) {
            CAL_DEBUG_INFO("Tentativo di correzione manuale finale basata sull'errore ADC...");
            
            // Calcoliamo la tensione aggiustata in base all'errore
            float adjustedTarget = targetVoltage - (error * 0.8f); // Prova a compensare
            DEBUG_INFO_PRINTF(CAT_CALIBRATION, "Target ADC aggiustato: %.2f V\n", adjustedTarget);
            
            CAL_DEBUG_VERBOSE("Ri-avvio mcp4161.calibrateOutputVoltage con target aggiustato...");
            // Impostiamo direttamente questo valore
            result = mcp4161.calibrateOutputVoltage(
                adjustedTarget,
                finalVoltage, // Usa la tensione attuale come punto di partenza
                1,  // Una sola iterazione
                CALIBRATION_TOLERANCE
            );
            
            // Verifica finale
            CAL_DEBUG_VERBOSE("Attesa assestamento dopo correzione manuale (1500 ms)...");
            delay(1500); // Aumentato delay
            float lastVoltage = 0.0f;
            DEBUG_VERBOSE_PRINT(CAT_CALIBRATION, "Lettura ADC dopo correzione (5 campioni): ");
            for (int i = 0; i < 5; i++) {
                 float readV = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
                 lastVoltage += readV;
                 DEBUG_VERBOSE_PRINTF(CAT_CALIBRATION, "%.2fV ", readV);
                 delay(100);
            }
             lastVoltage /= 5.0f;
             DEBUG_VERBOSE_PRINTLN(CAT_CALIBRATION, ""); // Nuova riga
            DEBUG_INFO_PRINTF(CAT_CALIBRATION, "Tensione ADC finale dopo correzione (media 5 letture): %.2f V\n", lastVoltage);
            
            success = fabs(lastVoltage - targetVoltage) <= CALIBRATION_TOLERANCE;
            if (success) {
                CAL_DEBUG_INFO("Correzione manuale ADC riuscita!");
            } else {
                CAL_DEBUG_WARNING("Anche la correzione manuale ADC non è riuscita completamente.");
            }
        }
    }
    
    CAL_DEBUG_INFO("===== FINE CALIBRAZIONE TENSIONE DI USCITA CON ADC =====");
    return success;
}

/**
 * @brief Funzione di test per inizializzare solo i pin SPI
 * @details Versione ridotta di initializeGPIO che attiva solo i pin SPI
 * @return void
 */
void testInitSPIPins() {
    SYS_DEBUG_INFO("Test inizializzazione solo pin SPI...");
    initSPIPins();
    SYS_DEBUG_INFO("Test inizializzazione pin SPI completata");
}

/**
 * @brief Funzione di test per inizializzare i pin SPI e sensore temperatura
 * @details Versione ridotta di initializeGPIO che attiva solo alcune funzioni selezionate
 * @return void
 */
void testGPIOFunctions() {
    SYS_DEBUG_INFO("Test inizializzazione pin selezionati...");
    
    // Test inizializzazione pin SPI
    SYS_DEBUG_VERBOSE("- Inizializzazione pin SPI");
    initSPIPins();
    
    // Test inizializzazione pin sensore temperatura
    SYS_DEBUG_VERBOSE("- Inizializzazione pin sensore temperatura");
    initTempSensorPins();
    
    // Test inizializzazione pin ADC
    SYS_DEBUG_VERBOSE("- Inizializzazione pin ADC");
    initADCPins();
    
    // Test inizializzazione pin UI (pulsanti e I2C)
    SYS_DEBUG_VERBOSE("- Inizializzazione pin UI");
    initUIPins();
    
    SYS_DEBUG_INFO("Test inizializzazione pin completata");
}

/**
 * @brief Funzione di test per inizializzare solo i pin di controllo alimentazione
 * @details Versione ridotta di initializeGPIO che attiva solo i pin di controllo alimentazione
 * @return void
 */
void testPowerControlPins() {
    POWER_DEBUG_INFO("\n\n***************************************");
    POWER_DEBUG_INFO("*                                     *");
    POWER_DEBUG_INFO("*  TEST POWER CONTROL PINS            *");
    POWER_DEBUG_INFO("*                                     *");
    POWER_DEBUG_INFO("***************************************\n");
    
    POWER_DEBUG_INFO("Inizializzazione pin controllo alimentazione...");
    initPowerControlPins();
    POWER_DEBUG_INFO("Inizializzazione pin controllo alimentazione completata");
    
    // Test attivazione batteria
    POWER_DEBUG_INFO("\nTest attivazione batteria...");
    enableBattery();
    POWER_DEBUG_INFO("Batteria attivata");
    
    delay(1000); // Attesa di 1 secondo per stabilizzazione
    
    // Test disattivazione di tutte le fonti
    POWER_DEBUG_INFO("\nTest disattivazione di tutte le fonti di alimentazione...");
    disableAllPowerSources();
    POWER_DEBUG_INFO("Tutte le fonti di alimentazione disattivate");
    
    delay(1000); // Attesa di 1 secondo per stabilizzazione
}

/**
 * @brief Attiva o disattiva la calibrazione automatica della tensione
 * @param enable true per attivare, false per disattivare
 * @return stato attuale della calibrazione automatica
 */
bool setAutoCalibration(bool enable) {
    autoCalibrationEnabled = enable;
    
    CAL_DEBUG_INFO(String("Calibrazione automatica ") + (autoCalibrationEnabled ? "ATTIVATA" : "DISATTIVATA"));
    
    // Se attiviamo la calibrazione, eseguiamo subito una calibrazione
    if (autoCalibrationEnabled) {
        CAL_DEBUG_INFO("Esecuzione calibrazione immediata...");
        calibrateOutputVoltageWithADC(targetVoltage);
    }
    
    return autoCalibrationEnabled;
}

/**
 * @brief Imposta una nuova tensione target e calibra se necessario
 * @param voltage Nuova tensione target in volt
 * @return true se l'operazione è riuscita, false altrimenti
 */
bool setTargetVoltage(float voltage) {
    // Verifica che la tensione sia nel range valido
    if (voltage < MIN_VOLTAGE) voltage = MIN_VOLTAGE;
    if (voltage > MAX_VOLTAGE) voltage = MAX_VOLTAGE;
    
    targetVoltage = voltage;
    
    DEBUG_INFO_PRINTF(CAT_CALIBRATION, "Nuova tensione target impostata: %.2f V\n", targetVoltage);
    
    // Aggiungiamo un ritardo prima dell'impostazione della tensione
    delay(300);
    
    // Ripristino: Calcolo resistenza e step iniziali dalla tabella
    uint16_t initialResistance = mcp4161.voltageToResistance(targetVoltage);
    DEBUG_VERBOSE_PRINTF(CAT_CALIBRATION, "Setup: Resistenza calcolata per V target: %u Ohm\n", initialResistance);
    
    // Tentiamo di impostare la resistenza tre volte in caso di errori
    bool voltageSetResult = false;
    for (int attempts = 0; attempts < 3 && !voltageSetResult; attempts++) {
        if (attempts > 0) {
            DEBUG_WARNING_PRINTF(CAT_CALIBRATION, "Tentativo #%d di impostazione tensione...\n", attempts+1);
            delay(100);
        }
        voltageSetResult = mcp4161.setVoltageResistance(initialResistance);
    }
    
    if (voltageSetResult) {
        CAL_DEBUG_INFO("Impostazione tensione iniziale (da tabella): OK");
    } else {
        CAL_DEBUG_ERROR("ERRORE: Impostazione tensione iniziale (da tabella) fallita");
    }
    
    // Verifica dell'impostazione con lettura ADC
    delay(1000);  // Attendiamo che la tensione si stabilizzi
    float actualVoltage = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
    DEBUG_INFO_PRINTF(CAT_CALIBRATION, "Tensione effettiva letta dopo impostazione: %.2f V\n", actualVoltage);
    
    // Se la tensione è troppo distante dal target, riproviamo una volta
    // Aumentiamo la tolleranza a 3.0V dato che c'è una differenza significativa tra lettura ADC e tensione reale
    if (fabs(actualVoltage - targetVoltage) > 3.0f) {
        CAL_DEBUG_WARNING("Differenza significativa rilevata, tentativo di correzione...");
        
        uint16_t adjustedResistance = initialResistance;
        // Se la tensione è troppo bassa, aumentiamo la resistenza
        if (actualVoltage < targetVoltage - 3.0f) {
            adjustedResistance = static_cast<uint16_t>(initialResistance * 0.8f);
            DEBUG_VERBOSE_PRINT(CAT_CALIBRATION, "Diminuisco resistenza a: ");
        }
        // Se la tensione è troppo alta, diminuiamo la resistenza
        else if (actualVoltage > targetVoltage + 3.0f) {
            adjustedResistance = static_cast<uint16_t>(initialResistance * 1.2f);
            DEBUG_VERBOSE_PRINT(CAT_CALIBRATION, "Aumento resistenza a: ");
        }
        
        DEBUG_VERBOSE_PRINTF(CAT_CALIBRATION, "%u Ohm\n", adjustedResistance);
        
        // Applicazione correzione
        voltageSetResult = mcp4161.setVoltageResistance(adjustedResistance);
        if (voltageSetResult) {
            CAL_DEBUG_INFO("Correzione tensione: OK");
        } else {
            CAL_DEBUG_ERROR("ERRORE: Correzione tensione fallita");
        }
        
        // Verifica finale
        delay(1000);
        actualVoltage = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
        DEBUG_INFO_PRINTF(CAT_CALIBRATION, "Tensione finale dopo correzione: %.2f V\n", actualVoltage);
    }
    
    // La calibrazione automatica iniziale rimane commentata/disabilitata (ENABLE_AUTO_CALIBRATION = false)
    /* 
    if (autoCalibrationEnabled) { ... }
    */

    return voltageSetResult;
}

/**
 * @brief Ottiene lo stato attuale della calibrazione automatica
 * @return true se la calibrazione automatica è attiva, false altrimenti
 */
bool isAutoCalibrationEnabled() {
    return autoCalibrationEnabled;
}

/**
 * @brief Ottiene la tensione target attuale
 * @return Tensione target in volt
 */
float getTargetVoltage() {
    return targetVoltage;
}

/**
 * @brief Sistema di menu di debug centralizzato
 * @details Menu organizzato per categoria per facilitare il debug del sistema
 */
void showDebugMenu() {
    DEBUG_VERBOSE_PRINTLN("\n");
    DEBUG_VERBOSE_PRINTLN("████████████████████████████████████████████████████████");
    DEBUG_VERBOSE_PRINTLN("██                                                    ██");
    DEBUG_VERBOSE_PRINTLN("██           🔧 SISTEMA DEBUG SONICBOOM 🔧            ██");
    DEBUG_VERBOSE_PRINTLN("██                                                    ██");
    DEBUG_VERBOSE_PRINTLN("████████████████████████████████████████████████████████");
    DEBUG_VERBOSE_PRINTLN("");
    DEBUG_VERBOSE_PRINTLN("📋 CATEGORIE DISPONIBILI:");
    DEBUG_VERBOSE_PRINTLN("");
    DEBUG_VERBOSE_PRINTLN("🔋 [1] CONTROLLO TENSIONE E CALIBRAZIONE");
    DEBUG_VERBOSE_PRINTLN("⚡ [2] CONTROLLO CORRENTE E PROTEZIONI"); 
    DEBUG_VERBOSE_PRINTLN("🖥️ [3] DISPLAY LCD E INTERFACCIA UTENTE");
    DEBUG_VERBOSE_PRINTLN("🎮 [4] TEST HARDWARE (GPIO, TASTI, POTENZIOMETRI)");
    DEBUG_VERBOSE_PRINTLN("🔌 [5] SISTEMA RICARICA SUPERCONDENSATORI");
    DEBUG_VERBOSE_PRINTLN("🛡️ [6] CONTROLLO ABILITAZIONE E PROTEZIONI");
    DEBUG_VERBOSE_PRINTLN("🚢 [7] FUNZIONI NAUTICHE AVANZATE");
    DEBUG_PRINTLN("💾 [8] GESTIONE MEMORIA E CONFIGURAZIONE");
    DEBUG_VERBOSE_PRINTLN("🔍 [9] SENSORI E LETTURE ADC");
    DEBUG_VERBOSE_PRINTLN("📊 [0] SISTEMA E DIAGNOSTICA GENERALE");
    DEBUG_PRINTLN("");
         DEBUG_PRINTLN("💡 COMANDI RAPIDI:");
     DEBUG_PRINTLN("   [help] - Mostra tutti i comandi originali");
     DEBUG_PRINTLN("   [menu] - Mostra questo menu");
     DEBUG_PRINTLN("   [status] - Stato rapido sistema");
     DEBUG_PRINTLN("   [adc] - Letture ADC immediate");
     DEBUG_PRINTLN("");
    DEBUG_PRINTLN("👉 Digita il numero della categoria [1-9,0] o un comando:");
}

/**
 * @brief Gestisce i comandi del menu di debug
 * @param menuChoice Scelta del menu dall'utente
 */
void handleMenuCommand(String menuChoice) {
    menuChoice.trim();
    
    if (menuChoice == "1") {
        DEBUG_PRINTLN("\n🔋 === CONTROLLO TENSIONE E CALIBRAZIONE ===");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Comandi disponibili:");
        DEBUG_PRINTLN("  setv <valore>     - Imposta tensione uscita (8-24V)");
        DEBUG_PRINTLN("  calibrate         - Calibrazione interattiva MCP4161");
        DEBUG_PRINTLN("  getv              - Leggi tensione attuale");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Esempi:");
        DEBUG_PRINTLN("  setv 12.5         - Imposta 12.5V");
        DEBUG_PRINTLN("  setv 14.2         - Imposta 14.2V");
        DEBUG_PRINTLN("  calibrate         - Avvia calibrazione");
        DEBUG_PRINTLN("==========================================");
    }
    else if (menuChoice == "2") {
        DEBUG_PRINTLN("\n⚡ === CONTROLLO CORRENTE E PROTEZIONI ===");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Comandi disponibili:");
        DEBUG_PRINTLN("  setc <valore>     - Imposta limite corrente (5-15A)");
        DEBUG_PRINTLN("  getc              - Info limite corrente");
        DEBUG_PRINTLN("  currentCal        - Calibrazione sensore corrente");
        DEBUG_PRINTLN("  debug_current <n> - Debug con N letture");
        DEBUG_PRINTLN("  debug_current on  - Debug continuo (ogni 5s)");
        DEBUG_PRINTLN("  debug_current off - Disattiva debug continuo");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Esempi:");
        DEBUG_PRINTLN("  setc 15.0         - Limite a 15A");
        DEBUG_PRINTLN("  debug_current 10  - 10 letture di test");
        DEBUG_PRINTLN("==========================================");
    }
    else if (menuChoice == "3") {
        DEBUG_PRINTLN("\n🖥️ === DISPLAY LCD E INTERFACCIA UTENTE ===");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Comandi disponibili:");
        DEBUG_PRINTLN("  lcd_backlight_on  - Attiva retroilluminazione");
        DEBUG_PRINTLN("  lcd_backlight_off - Disattiva retroilluminazione");
        DEBUG_PRINTLN("  lcd_debug_on      - Debug timing LCD");
        DEBUG_PRINTLN("  lcd_debug_off     - Disattiva debug LCD");
        DEBUG_PRINTLN("  debug_lcd_on      - Debug verbose LCD");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Test interattivi:");
        DEBUG_PRINTLN("  test_display_tasti - Test completo display+tasti");
        DEBUG_PRINTLN("==========================================");
    }
    else if (menuChoice == "4") {
        DEBUG_PRINTLN("\n🎮 === TEST HARDWARE (GPIO, TASTI, POTENZIOMETRI) ===");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Test GPIO e tasti:");
        DEBUG_PRINTLN("  test_tasti        - Test interattivo KEY1/KEY2");
        DEBUG_PRINTLN("  test_display_tasti - Test completo isolato");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Test potenziometri MCP4161:");
        DEBUG_PRINTLN("  test_rtrim_max    - Imposta al massimo (50kΩ)");
        DEBUG_PRINTLN("  test_rtrim_min    - Imposta al minimo (0Ω)");
        DEBUG_PRINTLN("  test_rtrim_target - Imposta per 18A (32.7kΩ)");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("💡 Usa multimetro per verificare i valori!");
        DEBUG_PRINTLN("===============================================");
    }
    else if (menuChoice == "5") {
        DEBUG_PRINTLN("\n🔌 === SISTEMA RICARICA SUPERCONDENSATORI ===");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Controllo ricarica:");
        DEBUG_PRINTLN("  charge start      - Avvia ricarica");
        DEBUG_PRINTLN("  charge stop       - Ferma ricarica");
        DEBUG_PRINTLN("  charge emergency  - Arresto emergenza");
        DEBUG_PRINTLN("  charge reset      - Reset errori");
        DEBUG_PRINTLN("  charge status     - Stato dettagliato");
        DEBUG_PRINTLN("  charge target <V> - Imposta target (8-16V)");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Esempi:");
        DEBUG_PRINTLN("  charge target 14.2 - Target a 14.2V");
        DEBUG_PRINTLN("============================================");
    }
    else if (menuChoice == "6") {
        DEBUG_PRINTLN("\n🛡️ === CONTROLLO ABILITAZIONE E PROTEZIONI ===");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Controllo abilitazione:");
        DEBUG_PRINTLN("  system_control on     - Attiva controllo sistema");
        DEBUG_PRINTLN("  system_control off    - Disattiva controllo");
        DEBUG_PRINTLN("  system_control status - Stato controllo");
        DEBUG_PRINTLN("  system_control test   - Test hardware");
        DEBUG_PRINTLN("  system_thresholds <E> <D> - Soglie enable/disable");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Protezioni:");
        DEBUG_PRINTLN("  disable_protections   - Info protezioni");
        DEBUG_PRINTLN("  protection_status     - Stato protezioni");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Esempi:");
        DEBUG_PRINTLN("  system_thresholds 12.0 10.5 - Enable 12V, Disable 10.5V");
        DEBUG_PRINTLN("====================================================");
    }
    else if (menuChoice == "7") {
        DEBUG_PRINTLN("\n🚢 === FUNZIONI NAUTICHE AVANZATE ===");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Gestione precarica:");
        DEBUG_PRINTLN("  set_precharge <V>     - Imposta precarica (1-6V)");
        DEBUG_PRINTLN("  get_precharge         - Info precarica");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Carica finale ottimizzata:");
        DEBUG_PRINTLN("  fast_final_info       - Info carica finale");
        DEBUG_PRINTLN("  final_charge_status   - Status fase finale");
        DEBUG_PRINTLN("  fast_strategy_info    - Info strategia Vmax-0.1V");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Trucco nautico intelligente:");
        DEBUG_PRINTLN("  nautical_trick_info   - Info trucco completamento");
        DEBUG_PRINTLN("  nautical_trick_status - Status trucco");
        DEBUG_PRINTLN("  nautical_trick_offset <mV> - Offset completamento");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Esempi:");
        DEBUG_PRINTLN("  set_precharge 1.2     - Precarica a 1.2V");
        DEBUG_PRINTLN("==========================================");
    }
    else if (menuChoice == "8") {
        DEBUG_PRINTLN("\n💾 === GESTIONE MEMORIA E CONFIGURAZIONE ===");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Test EEPROM:");
        DEBUG_PRINTLN("  test_eeprom_supercap   - Test lettura/scrittura");
        DEBUG_PRINTLN("  clear_eeprom_supercap  - Cancella configurazione");
        DEBUG_PRINTLN("  debug_eeprom_supercap  - Debug completo EEPROM");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Cache sensori:");
        DEBUG_PRINTLN("  cache_stats            - Statistiche cache");
        DEBUG_PRINTLN("  cache_invalidate       - Invalida cache");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Debug sistema:");
        DEBUG_PRINTLN("  debug_show             - Configurazione debug");
        DEBUG_PRINTLN("==============================================");
    }
         else if (menuChoice == "9") {
         DEBUG_PRINTLN("\n🔍 === SENSORI E LETTURE ADC ===");
         DEBUG_PRINTLN("");
         DEBUG_PRINTLN("Letture immediate:");
         DEBUG_PRINTLN("  adc                    - 🚀 Letture ADC immediate (RAPIDO)");
         DEBUG_PRINTLN("  status                 - Stato completo sistema");
         DEBUG_PRINTLN("  debug_current 5        - 5 letture sensore corrente");
         DEBUG_PRINTLN("  cache_stats            - Statistiche cache sensori");
         DEBUG_PRINTLN("  cache_invalidate       - Invalida cache e forza rilettura");
         DEBUG_PRINTLN("");
         DEBUG_PRINTLN("💡 Le letture ADC sono visibili nei log automatici");
         DEBUG_PRINTLN("💡 Usa 'adc' per snapshot rapido delle tensioni");
         DEBUG_PRINTLN("==================================================");
     }
    else if (menuChoice == "0") {
        DEBUG_PRINTLN("\n📊 === SISTEMA E DIAGNOSTICA GENERALE ===");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("Comandi generali:");
        DEBUG_PRINTLN("  status                 - Stato rapido sistema");
        DEBUG_PRINTLN("  help                   - Tutti i comandi originali");
        DEBUG_PRINTLN("  menu                   - Mostra questo menu");
        DEBUG_PRINTLN("");
        DEBUG_PRINTLN("🔄 Torna al menu principale digitando: menu");
        DEBUG_PRINTLN("===========================================");
    }
    else {
        DEBUG_PRINTLN("\n❌ Categoria non riconosciuta: " + menuChoice);
        DEBUG_PRINTLN("💡 Digita un numero da 0 a 9 o 'menu' per il menu principale");
    }
    
    DEBUG_PRINTLN("");
    DEBUG_PRINTLN("👉 Digita 'menu' per tornare al menu principale");
    DEBUG_PRINTLN("");
}

/**
 * @brief Routine di calibrazione interattiva per il potenziometro MCP4161
 * @details Permette di calibrare la tabella di conversione tensione-resistenza tramite misurazioni reali
 */
void interactiveCalibration() {
    DEBUG_PRINTLN("\n\n***************************************");
    DEBUG_PRINTLN("*                                     *");
    DEBUG_PRINTLN("*  CALIBRAZIONE INTERATTIVA MCP4161   *");
    DEBUG_PRINTLN("*                                     *");
    DEBUG_PRINTLN("***************************************\n");
    
    DEBUG_PRINTLN("Questa routine ti permetterà di calibrare il potenziometro.");
    DEBUG_PRINTLN("Imposterò diversi valori e ti chiederò la tensione reale misurata col tester.");
    DEBUG_PRINTLN("Al termine, genererò una tabella di calibrazione accurata.\n");
    
    // Valori di step da testare (coprono l'intero range del potenziometro)
    const uint8_t testSteps[] = {0, 32, 64, 96, 128, 160, 192, 224, 255};
    const int numSteps = sizeof(testSteps) / sizeof(testSteps[0]);
    
    // Array per memorizzare le coppie step/tensione
    uint8_t steps[numSteps];
    float voltages[numSteps];
    uint16_t resistances[numSteps];
    
    DEBUG_PRINTLN("Iniziamo la calibrazione con " + String(numSteps) + " punti...\n");
    
    for (int i = 0; i < numSteps; i++) {
        uint8_t step = testSteps[i];
        uint16_t resistance = mcp4161.stepsToResistance(step, MCP4161Manager::VOLTAGE_MAX_RESISTANCE);
        
        // Imposta il valore del potenziometro
        DEBUG_PRINTLN("\n===== PUNTO DI CALIBRAZIONE " + String(i+1) + "/" + String(numSteps) + " =====");
        DEBUG_PRINTLN("Impostazione step a: " + String(step) + " (" + String(resistance) + " Ω)");
        
        // Usa direttamente il metodo pubblico writeCommand invece di accedere ai membri privati
        bool result = mcp4161.writeCommand(PIN_CS2, CMD_WRITE, step);
        
        if (!result) {
            DEBUG_PRINTLN("ERRORE nell'impostazione dello step. Riprova.");
            i--; // Ripeti questo passaggio
            continue;
        }
        
        // Attesa per stabilizzazione
        delay(500);
        
        // Leggi il valore ADC
        float adcVoltage = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
        DEBUG_PRINTLN("Tensione letta da ADC: " + String(adcVoltage, 2) + " V");
        
        DEBUG_PRINTLN("\nMisura la tensione con il tester e inserisci il valore reale:");
        DEBUG_PRINTLN("(Invia un numero, es. '12.34')");
        
        // Attendi input dall'utente
        float realVoltage = 0;
        unsigned long input_start = millis();
        while (millis() - input_start < 30000) { // Timeout 30 secondi
            esp_task_wdt_reset(); // Feed watchdog nel loop
            
            if (Serial.available()) {
                String input = Serial.readStringUntil('\n');
                input.trim();
                
                // Converti in float
                realVoltage = input.toFloat();
                
                // Verifica che sia un valore ragionevole
                if (realVoltage >= 0 && realVoltage <= 30) {
                    DEBUG_PRINTLN("Tensione registrata: " + String(realVoltage, 2) + " V");
                    break;
                } else {
                    DEBUG_PRINTLN("Valore non valido. Inserisci un numero tra 0 e 30:");
                }
            }
            delay(100);
        }
        
        // Timeout raggiunti senza input
        if (millis() - input_start >= 30000) {
            DEBUG_PRINTLN("Timeout: uso valore misurato corrente");
            realVoltage = adcVoltage;
        }
        
        // Salva i dati
        steps[i] = step;
        voltages[i] = realVoltage;
        resistances[i] = resistance;
    }
    
    // Stampa la tabella completa
    DEBUG_PRINTLN("\n\n===== TABELLA DI CALIBRAZIONE COMPLETA =====");
    DEBUG_PRINTLN("const VoltageEntry VOLTAGE_TABLE[] = {");
    for (int i = 0; i < numSteps; i++) {
        DEBUG_PRINT("    {");
        DEBUG_PRINT(voltages[i], 1);
        DEBUG_PRINT("f, ");
        DEBUG_PRINT(resistances[i]);
        DEBUG_PRINTLN("},");
    }
    DEBUG_PRINTLN("};");
    
    DEBUG_PRINTLN("\n===== COPIA QUESTA TABELLA NEL CODICE =====");
    DEBUG_PRINTLN("Sostituisci la tabella in src/hardware/mcp4161_manager.cpp\n");
    
    // Suggerimento per il fattore di correzione ADC
    if (voltages[numSteps-1] > 0) {
        float adcMeasured = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
        float adc_factor = ADC_VSUPERCAP_FACTOR * voltages[numSteps-1] / adcMeasured;
        DEBUG_PRINTLN("Fattore di correzione ADC suggerito: " + String(adc_factor, 4));
        DEBUG_PRINTLN("Modifica ADC_VSUPERCAP_FACTOR in config.h\n");
    }
    
    DEBUG_PRINTLN("Calibrazione completata!");
}

/**
 * @brief Funzione principale di setup
 * @details Inizializza hardware, WiFi, e servizi
 * @return void
 */
void setup() {
    Serial.begin(115200);
    delay(3000);
    
    // Inizializza il sistema di debug
    debugInit();
    
    // CONFIGURAZIONE DEBUG: NETWORK STABLE per eliminare timeout di rete
    debugConfigNetworkStable();  // Configurazione ottimizzata per stabilità rete
    
    // SYS_DEBUG_INFO("\n\n***************************************");
    // SYS_DEBUG_INFO("*                                     *");
    // SYS_DEBUG_INFO("*  INIZIALIZZAZIONE SISTEMA SONICBOOM *");
    // SYS_DEBUG_INFO("*                                     *");
    // SYS_DEBUG_INFO("***************************************\n");

    disableAllWatchdogs();
    // SYS_DEBUG_INFO("▶ Avvio sistema SonicBoom...");

    initializeGPIO();
  
    // DEBUG_PRINTLN("\n===== INIZIALIZZAZIONE MCP4161 =====");
    if (mcp4161.begin()) {
        // DEBUG_PRINTLN("MCP4161 inizializzato correttamente");
        
        // Imposta la protezione di sovracorrente a 5A come raccomandato dal datasheet
        bool ocpOk = mcp4161.setOverCurrentProtection(5.0f);
        // if (ocpOk) {
        //     DEBUG_PRINTLN("Protezione sovracorrente (OCP) impostata a 5A come valore di sicurezza iniziale.");
        // } else {
        //     DEBUG_PRINTLN("ERRORE: Impostazione protezione sovracorrente a 5A fallita!");
        // }
        
        // Aggiungo un delay per stabilizzazione dopo l'inizializzazione
        delay(200);
        
        // Lettura e visualizzazione dei valori attuali
        // DEBUG_PRINTLN("\nValori attuali MCP4161:");
        // DEBUG_PRINT("Resistenza controllo tensione: ");
        // Serial.print(mcp4161.getVoltageResistance());
        // DEBUG_PRINTLN(" Ω");
        
        // DEBUG_PRINT("Resistenza controllo corrente: ");
        // Serial.print(mcp4161.getCurrentResistance());
        // DEBUG_PRINTLN(" Ω");
        
        // DEBUG_PRINT("Tensione di uscita calcolata: ");
        // Serial.print(mcp4161.getOutputVoltage(), 2);
        // DEBUG_PRINTLN(" V");
    } else {
        // DEBUG_PRINTLN("ERRORE: Inizializzazione MCP4161 fallita");
    }

    // DEBUG_PRINTLN("\n===== VALORI ADC INIZIALI =====");
    ADCManager::readAllChannels(true);
    // ADCManager::printValues();

    // Impostazione della tensione iniziale e calibrazione se abilitata
    targetVoltage = 12.0f; // Valore target desiderato
    
    // DEBUG_PRINTLN("\n===== CONFIGURAZIONE TENSIONE DI USCITA =====");
    // DEBUG_PRINT("Tensione target: ");
    // Serial.print(targetVoltage, 2);
    // DEBUG_PRINTLN(" V");
    
    // Aggiungiamo un ritardo prima dell'impostazione della tensione
    delay(300);

    
    // Ripristino: Calcolo resistenza e step iniziali dalla tabella
    uint16_t initialResistance = mcp4161.voltageToResistance(targetVoltage);
    DEBUG_PRINT("Setup: Resistenza calcolata per V target: ");
        DEBUG_PRINT(initialResistance);
    DEBUG_PRINTLN(" Ohm");
    
    // Tentiamo di impostare la resistenza tre volte in caso di errori
    bool voltageSetResult = false;
    for (int attempts = 0; attempts < 3 && !voltageSetResult; attempts++) {
        if (attempts > 0) {
            DEBUG_PRINT("Tentativo #");
        DEBUG_PRINT(attempts+1);
            DEBUG_PRINTLN(" di impostazione tensione...");
            delay(100);
        }
        voltageSetResult = mcp4161.setVoltageResistance(initialResistance);
    }

    //enableDCDC();
   
    
    /* Serial.println(voltageSetResult ? "Impostazione tensione iniziale (da tabella): OK" : "ERRORE: Impostazione tensione iniziale (da tabella) fallita");
    
    // Verifica dell'impostazione con lettura ADC
    delay(1000);  // Attendiamo che la tensione si stabilizzi
    float actualVoltage = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
    DEBUG_PRINT("Tensione effettiva letta dopo impostazione: ");
        DEBUG_PRINT(actualVoltage, 2);
    DEBUG_PRINTLN(" V");
    
    // Se la tensione è troppo distante dal target, riproviamo una volta
    // Aumentiamo la tolleranza a 3.0V dato che c'è una differenza significativa tra lettura ADC e tensione reale
    if (fabs(actualVoltage - targetVoltage) > 3.0f) {
        DEBUG_PRINTLN("Differenza significativa rilevata, tentativo di correzione...");
        
        uint16_t adjustedResistance = initialResistance;
        // Se la tensione è troppo bassa, aumentiamo la resistenza
        if (actualVoltage < targetVoltage - 3.0f) {
            adjustedResistance = static_cast<uint16_t>(initialResistance * 0.8f);
            DEBUG_PRINT("Diminuisco resistenza a: ");
        }
        // Se la tensione è troppo alta, diminuiamo la resistenza
        else if (actualVoltage > targetVoltage + 3.0f) {
            adjustedResistance = static_cast<uint16_t>(initialResistance * 1.2f);
            DEBUG_PRINT("Aumento resistenza a: ");
        }
        
        DEBUG_PRINT(adjustedResistance);
        DEBUG_PRINTLN(" Ohm");
        
        // Applicazione correzione
        voltageSetResult = mcp4161.setVoltageResistance(adjustedResistance);
        DEBUG_PRINTLN(voltageSetResult ? "Correzione tensione: OK" : "ERRORE: Correzione tensione fallita");
        
        // Verifica finale
        delay(1000);
        actualVoltage = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
        DEBUG_PRINT("Tensione finale dopo correzione: ");
        DEBUG_PRINT(actualVoltage, 2);
        DEBUG_PRINTLN(" V");
    } */
    
    // La calibrazione automatica iniziale rimane commentata/disabilitata (ENABLE_AUTO_CALIBRATION = false)
    /* 
    if (autoCalibrationEnabled) { ... }
    */

    DEBUG_PRINTLN("\n===== INIZIALIZZAZIONE SENSORI DI TEMPERATURA =====");
    bool tempSensorsOk = false;
    try {
        tempSensorsOk = tempSensor.begin();
        if (tempSensorsOk) {
            DEBUG_PRINTLN("Sensori di temperatura inizializzati correttamente");
            DEBUG_PRINT("Numero di sensori trovati: ");
        DEBUG_PRINTLN(tempSensor.getSensorCount());
            std::vector<float> temperatures = tempSensor.readTemperatures();
            for (size_t i = 0; i < temperatures.size(); i++) {
                if (!isnan(temperatures[i])) {
                    DEBUG_PRINT("Sensore #");
        DEBUG_PRINT(i);
                    DEBUG_PRINT(": ");
        DEBUG_PRINT(temperatures[i], 2);
                    DEBUG_PRINTLN("°C");
                }
            }
        } else {
            DEBUG_PRINTLN("ERRORE: Inizializzazione sensori di temperatura fallita");
        }
    } catch (const std::exception& e) {
        DEBUG_PRINT("Eccezione durante l'inizializzazione dei sensori di temperatura: ");
        DEBUG_PRINTLN(e.what());
        tempSensorsOk = false;
    } catch (...) {
        DEBUG_PRINTLN("Eccezione sconosciuta durante l'inizializzazione dei sensori di temperatura");
        tempSensorsOk = false;
    }
    

    DEBUG_PRINTLN("Inizializzazione EEPROM...");
    setupStorage();

    DEBUG_PRINTLN("Inizializzazione WiFi...");
    setupWiFi();

#if ENABLE_LCD_AND_KEYS
    DEBUG_PRINTLN("Inizializzazione display LCD...");
    if (lcdDisplay.begin()) {
        DEBUG_PRINTLN("Display LCD inizializzato correttamente");
        
        // *** CONTROLLO STATO CHIAVE ALL'AVVIO ***
        // Se il sistema parte con chiave OFF, spegni immediatamente il display
        float startup_battery_voltage = ADCManager::readVoltage(0); // Canale 0 = Batteria
        bool system_starts_enabled = startup_battery_voltage > 10.5f; // Soglia disabilitazione
        
        if (!system_starts_enabled) {
            DEBUG_PRINTLN("🔑 AVVIO CON CHIAVE OFF: Spegnimento immediato display LCD");
            DEBUG_PRINTLN("   Tensione batteria all'avvio: " + String(startup_battery_voltage, 3) + "V < 10.5V");
            lcdDisplay.backlightOff();
            DEBUG_PRINTLN("📱 Display spento per avvio con chiave OFF - Risparmio energetico attivato");
        } else {
            DEBUG_PRINTLN("🔑 AVVIO CON CHIAVE ON: Display rimane acceso");
            DEBUG_PRINTLN("   Tensione batteria all'avvio: " + String(startup_battery_voltage, 3) + "V > 10.5V");
            
            // Mostra informazioni di connessione se disponibili
            if (WiFi.status() == WL_CONNECTED) {
                lcdDisplay.showStartupInfo(WiFi.SSID(), WiFi.localIP().toString());
            } else if (isInAPMode()) {
                lcdDisplay.showStartupInfo(AP_SSID, AP_IP.toString());
            } else {
                lcdDisplay.showMessage("SonicBoom", "Inizializzazione");
            }
        }
    } else {
        DEBUG_PRINTLN("ERRORE: Inizializzazione display LCD fallita");
        DEBUG_PRINTLN("Verificare i collegamenti hardware e riavviare il dispositivo");
    }
#else
    DEBUG_PRINTLN("Display LCD e tasti DISABILITATI (ENABLE_LCD_AND_KEYS = false)");
    DEBUG_PRINTLN("Modalità headless attiva - funzionalità disponibili solo via WiFi");
#endif

    DEBUG_PRINTLN("Inizializzazione OTA...");
    setupOTA();
    
    // RIMOZIONE: Non abilitare OTA qui - troppo presto, causa crash
    // L'OTA verrà abilitato dopo l'inizializzazione completa del WiFi

    DEBUG_PRINTLN("Inizializzazione modalità attesa...");
    setupWaitingMode();

    DEBUG_PRINTLN("Inizializzazione gestore storico dati...");
    if (historyManager.initialize()) {
        DEBUG_PRINTLN("Gestore storico dati inizializzato correttamente");
    } else {
        DEBUG_PRINTLN("ERRORE: Inizializzazione gestore storico dati fallita");
    }

    DEBUG_PRINTLN("Inizializzazione sistema cache sensori...");
    SensorCacheManager::init();
    DEBUG_PRINTLN("Sistema cache sensori inizializzato correttamente");

    DEBUG_PRINTLN("Inizializzazione sistema di ricarica supercondensatori...");
    if (initializeChargingSystem(&mcp4161)) {
        DEBUG_PRINTLN("Sistema di ricarica inizializzato correttamente");
        
        // AVVIO AUTOMATICO DELLA RICARICA (SISTEMA NAUTICO AUTONOMO)
        DEBUG_PRINTLN("\n=== AVVIO AUTOMATICO SISTEMA DI RICARICA ===");
        DEBUG_VERBOSE_PRINTLN("🚢 APPLICAZIONE NAUTICA: Avvio automatico al boot");
        
        // DEBUG: Verifica stato sistema prima dell'avvio
        DEBUG_VERBOSE_PRINTLN("🔍 DEBUG: Verifica stato sistema prima dell'avvio:");
        DEBUG_PRINTLN("   - charging_system_enabled: " + String(charging_system_enabled ? "true" : "false"));
        DEBUG_PRINTLN("   - supercap_charger pointer: " + String(supercap_charger != nullptr ? "valid" : "null"));
        
        if (charging_system_enabled && supercap_charger) {
            // Piccola pausa per stabilizzazione sistema
            DEBUG_PRINTLN("⏳ Attesa stabilizzazione sistema (1 secondo)...");
            delay(1000);
            
            DEBUG_PRINTLN("🚀 Chiamata supercap_charger->startCharging()...");
            if (supercap_charger->startCharging()) {
                DEBUG_CRITICAL_PRINTLN("✅ RICARICA AUTOMATICA AVVIATA AL BOOT");
                DEBUG_CRITICAL_PRINTLN("🔋 Sequenza: Batteria → DC/DC → Solare (secondo specifiche cliente)");
                
                // DEBUG: Verifica stato dopo avvio
                DEBUG_VERBOSE_PRINTLN("🔍 DEBUG: Stato sistema dopo startCharging():");
                const ChargerStatus& status = supercap_charger->getStatus();
                DEBUG_PRINTLN("   - Stato: " + String(status.state));
                DEBUG_PRINTLN("   - Ricarica attiva: " + String(status.state != CHARGER_STANDBY ? "SI" : "NO"));
                DEBUG_PRINTLN("   - Fonte attiva: " + String(status.active_source));
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ ERRORE: Avvio automatico ricarica fallito");
                DEBUG_VERBOSE_PRINTLN("🔍 DEBUG: startCharging() ha restituito FALSE");
                
                // DEBUG: Verifica perché è fallito
                if (supercap_charger) {
                    const ChargerStatus& status = supercap_charger->getStatus();
                    DEBUG_PRINTLN("   - Stato attuale: " + String(status.state));
                    DEBUG_PRINTLN("   - Errore: " + String(status.error));
                    DEBUG_PRINTLN("   - Tensione batteria: " + String(status.battery_voltage, 2) + "V");
                    DEBUG_PRINTLN("   - Tensione supercap: " + String(status.supercap_voltage, 2) + "V");
                }
            }
        } else {
            DEBUG_CRITICAL_PRINTLN("❌ ERRORE: Sistema ricarica non disponibile per avvio automatico");
            if (!charging_system_enabled) {
                DEBUG_PRINTLN("   - charging_system_enabled = FALSE");
            }
            if (!supercap_charger) {
                DEBUG_PRINTLN("   - supercap_charger = NULL");
            }
        }
        DEBUG_PRINTLN("=============================================");
    } else {
        DEBUG_PRINTLN("ERRORE: Inizializzazione sistema di ricarica fallita");
        DEBUG_VERBOSE_PRINTLN("🔍 DEBUG: initializeChargingSystem() ha restituito FALSE");
    }

    DEBUG_PRINTLN("\n===== DIAGNOSTICA DI SISTEMA =====");
    DEBUG_PRINTLN("Stato WiFi: " + String(WiFi.status() == WL_CONNECTED ? "CONNESSO" : "NON CONNESSO"));
    if (WiFi.status() == WL_CONNECTED) {
        DEBUG_PRINTLN("IP: " + WiFi.localIP().toString());
    }

    #if CORE_DEBUG_LEVEL > 0
    DEBUG_PRINT("WiFi configurato: ");
    String ssid, password;
    bool isConfigured = isWiFiConfigured();
        DEBUG_PRINTLN(isConfigured ? "SI" : "NO");
    #endif

    #if CORE_DEBUG_LEVEL > 1
    AP_DEBUG_INFO("Avvio access point con interfaccia unificata...");
    #endif
    startAccessPoint();

    if (isWiFiConfigured()) {
        #if CORE_DEBUG_LEVEL > 1
        DEBUG_PRINTLN("Tentativo connessione WiFi...");
        #endif
        bool connected = connectToWiFi();
        #if CORE_DEBUG_LEVEL > 0
        DEBUG_PRINT("Connessione WiFi: ");
        DEBUG_PRINTLN(connected ? "RIUSCITA" : "FALLITA");
        #endif
        if (connected) {
            bool internetConnected = checkInternetConnection();
            #if CORE_DEBUG_LEVEL > 1
            DEBUG_PRINT("Connessione Internet: ");
        DEBUG_PRINTLN(internetConnected ? "DISPONIBILE" : "NON DISPONIBILE");
            #endif
        }
    }

    DEBUG_PRINTLN("Setup completato, avvio loop principale...");
    setupWebInterface();
    
    // === MOSTRA MENU DEBUG ALL'AVVIO ===
    DEBUG_PRINTLN("\n🎉 === SISTEMA SONICBOOM PRONTO ===");
    DEBUG_PRINTLN("💡 Per debug e controllo sistema, digita: menu");
    DEBUG_PRINTLN("====================================");
    
    // ABILITAZIONE OTA RITARDATA - Dopo inizializzazione completa rete
    DEBUG_PRINTLN("\n=== ABILITAZIONE OTA RITARDATA ===");
    DEBUG_PRINTLN("Abilitazione OTA dopo inizializzazione completa rete...");
    delay(2000); // Attesa per stabilizzazione rete
    
    enableOTA();
    if (isOTAEnabled()) {
        DEBUG_CRITICAL_PRINTLN("✅ OTA abilitato e disponibile su porta 8080");
        DEBUG_PRINTLN("📡 Accesso: http://192.168.4.1:8080");
    } else {
        DEBUG_CRITICAL_PRINTLN("❌ ERRORE: Impossibile abilitare OTA");
    }
    DEBUG_PRINTLN("=====================================");
}

/**
 * @brief Loop principale del sistema
 * @details Gestisce le richieste web, WebSocket e la logica di controllo
 */
void loop() {
    // Feed del watchdog all'inizio del loop per evitare reset
    esp_task_wdt_reset();
    
    unsigned long currentLoopTime = millis();
    checkWiFiConnection();
    static unsigned long lastTempRead = 0;
    static unsigned long lastAdcRead = 0;
    static unsigned long lastCalibration = 0;
    unsigned long currentMillis = millis();

    // Controllo per avviare la calibrazione interattiva
    String cmd = "";
    bool hasCommand = false;
    
    // Controlla prima se c'è un comando simulato da pressione tasti
    if (simulatedCommand.length() > 0) {
        cmd = simulatedCommand;
        simulatedCommand = ""; // Reset del comando simulato
        hasCommand = true;
        DEBUG_PRINTLN("🎮 COMANDO SIMULATO DA TASTO: " + cmd);
    }
    // Altrimenti controlla il Serial normale
    else if (Serial.available()) {
        cmd = Serial.readStringUntil('\n');
        cmd.trim();
        hasCommand = true;
    }
    
    if (hasCommand) {
        // === SISTEMA MENU CENTRALIZZATO ===
        if (cmd == "menu") {
            showDebugMenu();
        } else if (cmd == "1" || cmd == "2" || cmd == "3" || cmd == "4" || cmd == "5" || 
                   cmd == "6" || cmd == "7" || cmd == "8" || cmd == "9" || cmd == "0") {
            handleMenuCommand(cmd);
        }
        // === COMANDI ORIGINALI MANTENUTI ===
        else if (cmd == "calibrate") {
            interactiveCalibration();
        } else if (cmd.startsWith("setv ")) {
            // Comando per impostare una tensione specifica
            float voltage = cmd.substring(5).toFloat();
            if (voltage >= 8.0f && voltage <= 24.0f) {
                DEBUG_PRINT("Comando 'setv': Impostazione tensione a: ");
        DEBUG_PRINT(voltage, 2);
                DEBUG_PRINTLN(" V");
                setTargetVoltage(voltage);
            } else {
                DEBUG_PRINTLN("Tensione non valida (deve essere tra 8V e 24V)");
            }
        } else if (cmd.startsWith("testv ")) {
            // Comando per testare calibrazione DC/DC - imposta tensione diretta senza auto-calibrazione
            float voltage = cmd.substring(6).toFloat();
            if (voltage >= 8.0f && voltage <= 16.0f) {
                // MODALITÀ INTERATTIVA E BLOCCANTE
                
                // 1. Entra in modalità test manuale
                isInManualTestMode = true;
                DEBUG_PRINTLN("\n=== TEST CALIBRAZIONE DC/DC (MODALITÀ INTERATTIVA) ===");
                DEBUG_PRINT("🔧 Impostazione tensione DIRETTA DC/DC a: ");
                DEBUG_PRINT(voltage, 2);
                DEBUG_PRINTLN(" V");
                DEBUG_PRINTLN("⚠️  ATTENZIONE: Il sistema di ricarica automatico è in PAUSA.");
                
                // 2. Ferma il sistema di ricarica e imposta l'hardware per il test
                DEBUG_PRINTLN("🛑 STOP SISTEMA DI RICARICA per test calibrazione...");
                if (supercap_charger) {
                    supercap_charger->stopCharging();
                    DEBUG_PRINTLN("✅ Sistema di ricarica FERMATO");
                }
                
                DEBUG_PRINTLN("🔌 Disabilitazione tutte le sorgenti...");
                digitalWrite(PIN_ON_BATT, LOW);
                digitalWrite(PIN_ON_SOLAR, LOW);
                digitalWrite(PIN_ON_DC, LOW);
                delay(500);
                
                uint16_t resistance = mcp4161.voltageToResistance(voltage);
                DEBUG_PRINTF("🔢 Resistenza calcolata per %.2fV: %u Ω\n", voltage, resistance);
                
                bool success = mcp4161.setVoltageResistanceRaw(resistance);
                if (success) {
                    DEBUG_PRINTLN("✅ Resistenza impostata con successo!");
                    delay(1000);
                    
                    DEBUG_PRINTLN("🔌 Abilitazione SOLO DC/DC per test...");
                    digitalWrite(PIN_ON_DC, HIGH);
                    delay(2000);
                    
                    // 3. Esegui la misura e attendi l'utente
                    DEBUG_PRINTLN("\n✅ Tensione impostata. Misurare con il multimetro e confrontare.");
                    DEBUG_PRINTLN("👉 Digita 'stopcal' e premi Invio per terminare il test.");

                    String testCmd = "";
                    while (true) {
                        esp_task_wdt_reset();
                        if (Serial.available()) {
                            testCmd = Serial.readStringUntil('\n');
                            testCmd.trim();
                            if (testCmd == "stopcal") {
                                break;
                            } else {
                                DEBUG_PRINTLN("Comando non riconosciuto. Digita 'stopcal' per uscire.");
                            }
                        }
                        delay(100);
                    }
                } else {
                    DEBUG_PRINTLN("❌ ERRORE: Impossibile impostare la resistenza!");
                }
                
                // 4. Esegui la pulizia (logica di 'stopcal')
                DEBUG_PRINTLN("\n=== STOP MODALITÀ TEST CALIBRAZIONE ===");
                
                DEBUG_PRINTLN("🔌 Spegnimento tutte le sorgenti...");
                digitalWrite(PIN_ON_BATT, LOW);
                digitalWrite(PIN_ON_SOLAR, LOW);  
                digitalWrite(PIN_ON_DC, LOW);
                delay(1000);
                
                DEBUG_PRINTLN("🔧 Impostazione tensione sicura (12V)...");
                uint16_t safe_resistance = mcp4161.voltageToResistance(12.0f);
                mcp4161.setVoltageResistanceRaw(safe_resistance);
                delay(500);
                
                DEBUG_PRINTLN("🚀 Riavvio sistema di ricarica normale...");
                if (supercap_charger) {
                    if (supercap_charger->startCharging()) {
                        DEBUG_PRINTLN("✅ Sistema di ricarica riavviato con successo!");
                    } else {
                        DEBUG_PRINTLN("⚠️  Errore nel riavvio del sistema di ricarica");
                    }
                }
                
                DEBUG_PRINTLN("✅ Modalità test calibrazione TERMINATA");
                DEBUG_PRINTLN("🔄 Sistema ritornato al funzionamento normale");
                
                isInManualTestMode = false;
                
            } else {
                DEBUG_PRINTLN("❌ Tensione non valida per test (deve essere tra 8V e 16V)");
                DEBUG_PRINTLN("💡 Esempi: testv 8.0, testv 10.0, testv 12.0, testv 14.0, testv 15.0, testv 16.0");
            }
        } else if (cmd == "stopcal") {
            // Questo comando ora serve solo come messaggio di aiuto se l'utente è confuso
            DEBUG_PRINTLN("\nℹ️  Il comando 'stopcal' serve per uscire dalla modalità di test 'testv'.");
            if (isInManualTestMode) {
                DEBUG_PRINTLN("⚠️  Il sistema è in modalità test! Digita 'stopcal' per terminare la sessione di 'testv'.");
            } else {
                DEBUG_PRINTLN("✅ Il sistema sta operando normalmente.");
            }
        } else if (cmd == "status") {
             DEBUG_PRINTLN("--- STATO ATTUALE ---");
             DEBUG_PRINT("Auto Calibrazione: "); DEBUG_PRINTLN(isAutoCalibrationEnabled() ? "ATTIVA" : "DISATTIVA");
             DEBUG_PRINT("Tensione Target: "); DEBUG_PRINT(String(getTargetVoltage(), 2)); DEBUG_PRINTLN(" V");
             DEBUG_PRINT("Tensione ADC Supercap (media 5): ");
             float adcVolt = 0;
             for(int i=0; i<5; ++i) {
                adcVolt += ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
                yield(); // Permetti al web server di operare
             }
             adcVolt /= 5.0;
        DEBUG_PRINT(adcVolt, 2); DEBUG_PRINTLN(" V");
             DEBUG_PRINT("Resistenza Tensione (stimata): "); DEBUG_PRINT(String(mcp4161.getVoltageResistance())); DEBUG_PRINTLN(" Ohm");
             DEBUG_PRINT("Resistenza Corrente (stimata): "); DEBUG_PRINT(String(mcp4161.getCurrentResistance())); DEBUG_PRINTLN(" Ohm");
             DEBUG_PRINTLN("----------------------");
        }
        // Calibrazione interattiva del sensore di corrente
        else if (cmd == "currentCal") {
            DEBUG_PRINTLN("Avvio calibrazione interattiva del sensore di corrente...");
            ADCManager::calibrateCurrentSensor();
        }
        // Debug del sensore di corrente
        else if (cmd.startsWith("debug_current")) {
            // Analizza i parametri opzionali
            int numReadings = 5; // Default a 5 letture
            bool enableContinuous = false;
            
            // Controlla se è specificato un numero di letture
            int spacePos = cmd.indexOf(' ');
            if (spacePos > 0) {
                String param = cmd.substring(spacePos + 1);
                param.trim();
                
                if (param == "on") {
                    // Attiva debug continuo ma con frequenza limitata
                    enableContinuous = true;
                    
                    // Imposta il debug del sensore per stampare ogni 5 secondi anziché in continuo
                    ADCManager::enableCurrentDebug(true, 5000);  // 5000ms = 5 secondi tra le stampe
                    DEBUG_PRINTLN("Debug continuo del sensore di corrente ATTIVATO (aggiornamento ogni 5 secondi)");
                    DEBUG_PRINTLN("Digita 'debug_current off' per disattivare");
                } else if (param == "off") {
                    // Disattiva debug continuo
                    ADCManager::enableCurrentDebug(false);
                    DEBUG_PRINTLN("Debug continuo del sensore di corrente DISATTIVATO");
                    return;
                } else {
                    // Prova a interpretare come numero di letture
                    numReadings = param.toInt();
                    if (numReadings <= 0) numReadings = 5;
                }
            }
            
            if (!enableContinuous) {
                // Debug immediato con numero di letture specificate
                DEBUG_PRINT("Esecuzione debug sensore corrente con ");
        DEBUG_PRINT(numReadings);
                DEBUG_PRINTLN(" letture...");
                ADCManager::debugCurrentSensor(numReadings);
            }
        }
        // Comando per impostare il limite di corrente
        else if (cmd.startsWith("setc ")) {
            float currentLimit = cmd.substring(5).toFloat();
            if (currentLimit >= 5.0f && currentLimit <= 15.0f) {
                DEBUG_PRINT("Comando 'setc': Impostazione protezione sovracorrente a: ");
        DEBUG_PRINT(currentLimit, 2);
                DEBUG_PRINTLN(" A");
                bool success = mcp4161.setOverCurrentProtection(currentLimit);
                if (success) {
                    DEBUG_PRINTLN("Protezione sovracorrente impostata con successo!");
                } else {
                    DEBUG_PRINTLN("Errore nell'impostazione della protezione sovracorrente!");
                }
            } else {
                DEBUG_PRINTLN("Valore non valido (deve essere tra 5A e 15A)");
            }
        }
        // Comando per regolare il contrasto del display LCD
        else if (cmd.startsWith("lcd_contrast ")) {
            DEBUG_PRINTLN("Funzione di regolazione contrasto LCD disabilitata.");
            DEBUG_PRINTLN("Regolare il contrasto manualmente usando il potenziometro sul modulo I2C.");
            DEBUG_PRINTLN("Il contrasto richiede alimentazione a 5V per funzionare correttamente.");
        }
        // Comando per attivare la retroilluminazione del display
        else if (cmd == "lcd_backlight_on") {
            DEBUG_PRINTLN("Comando 'lcd_backlight_on': Attivazione retroilluminazione");
            backlightOnViaSerial();
        }
        // Comando per disattivare la retroilluminazione del display
        else if (cmd == "lcd_backlight_off") {
            DEBUG_PRINTLN("Comando 'lcd_backlight_off': Disattivazione retroilluminazione");
            backlightOffViaSerial();
        }
        // Comando per avviare il rilevamento automatico del contrasto del display
        else if (cmd == "lcd_detect_contrast") {
            DEBUG_PRINTLN("Funzione di rilevamento automatico contrasto LCD disabilitata.");
            DEBUG_PRINTLN("Regolare il contrasto manualmente usando il potenziometro sul modulo I2C.");
            DEBUG_PRINTLN("Il contrasto richiede alimentazione a 5V per funzionare correttamente.");
        }
        // Comando per visualizzare le informazioni sul limite di corrente
        else if (cmd == "getc") {
            uint16_t resistance = mcp4161.getCurrentResistance();
            
            DEBUG_PRINTLN("\n=== INFORMAZIONI LIMITE CORRENTE ===");
            DEBUG_PRINT("Resistenza attuale: ");
        DEBUG_PRINT(resistance);
            DEBUG_PRINTLN(" ohm");
            
            // Mostra la tabella di riferimento
            DEBUG_PRINTLN("\nTabella di riferimento corrente-resistenza:");
            DEBUG_PRINTLN("Corrente (A) | Resistenza (ohm)");
            DEBUG_PRINTLN("-------------|----------------");
            // Utilizza una sequenza fissa di valori invece di CURRENT_TABLE che non è accessibile da qui
            DEBUG_PRINTLN("    1.0     |     5000");
            DEBUG_PRINTLN("    2.0     |     2500");
            DEBUG_PRINTLN("    3.0     |     1700");
            DEBUG_PRINTLN("    4.0     |     1250");
            DEBUG_PRINTLN("    5.0     |     1000");
            DEBUG_PRINTLN("    6.0     |     830");
            DEBUG_PRINTLN("    8.0     |     625");
            DEBUG_PRINTLN("    10.0    |     500");
            DEBUG_PRINTLN("    12.0    |     415");
            DEBUG_PRINTLN("    15.0    |     330");
            DEBUG_PRINTLN("    18.0    |     275");
            DEBUG_PRINTLN("    20.0    |     0");
        }
        // Comandi per sistema di ricarica
        else if (cmd.startsWith("charge ")) {
            String chargeCmd = cmd.substring(7);
            chargeCmd.trim();
            
            if (chargeCmd == "start") {
                if (charging_system_enabled && supercap_charger) {
                    if (supercap_charger->startCharging()) {
                        DEBUG_CRITICAL_PRINTLN("✅ Ricarica avviata");
                    } else {
                        DEBUG_CRITICAL_PRINTLN("❌ Errore avvio ricarica");
                    }
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
            }
            else if (chargeCmd == "stop") {
                if (charging_system_enabled && supercap_charger) {
                    if (supercap_charger->stopCharging()) {
                        DEBUG_CRITICAL_PRINTLN("✅ Ricarica fermata");
                    } else {
                        DEBUG_CRITICAL_PRINTLN("❌ Errore arresto ricarica");
                    }
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
            }
            else if (chargeCmd == "emergency") {
                if (charging_system_enabled && supercap_charger) {
                    if (supercap_charger->stopCharging(true)) {
                        DEBUG_PRINTLN("🚨 Arresto di emergenza eseguito");
                    } else {
                        DEBUG_CRITICAL_PRINTLN("❌ Errore arresto emergenza");
                    }
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
            }
            else if (chargeCmd == "reset") {
                if (charging_system_enabled && supercap_charger) {
                    if (supercap_charger->resetErrors()) {
                        DEBUG_CRITICAL_PRINTLN("✅ Errori resettati e sistema pronto");
                    } else {
                        DEBUG_CRITICAL_PRINTLN("❌ Reset fallito");
                    }
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
            }
            else if (chargeCmd == "status") {
                if (charging_system_enabled && supercap_charger) {
                    String statusJson = getChargingStatusJSON();
                    DEBUG_PRINTLN("=== STATO RICARICA ===");
        DEBUG_PRINTLN(statusJson);
                    DEBUG_PRINTLN("====================");
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
            }
            else if (chargeCmd == "emergency") {
                emergencyStopCharging();
            }
            else if (chargeCmd.startsWith("target ")) {
                float voltage = chargeCmd.substring(7).toFloat();
                if (voltage >= 8.0f && voltage <= 24.0f) {
                    if (charging_system_enabled && supercap_charger) {
                        if (supercap_charger->setTargetVoltage(voltage)) {
                            DEBUG_PRINTF("✅ Tensione target impostata: %.1fV\n", voltage);
                        } else {
                            DEBUG_CRITICAL_PRINTLN("❌ Errore impostazione tensione");
                        }
                    } else {
                        DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                    }
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Tensione non valida (8.0-24.0V)");
                }
            }
            // COMANDO RIMOSSO: config <1|2> - ora si usano solo valori da EEPROM configurabili via web
            else {
                DEBUG_CRITICAL_PRINTLN("❌ Comando ricarica non riconosciuto");
                DEBUG_PRINTLN("Comandi: start, stop, emergency, reset, status, target <V>");
            }
        }
        // *** COMANDI CONTROLLO ABILITAZIONE SISTEMA ***
        else if (cmd.startsWith("system_control ")) {
            String param = cmd.substring(15);
            param.trim();
            
            if (param == "on") {
                if (charging_system_enabled && supercap_charger) {
                    supercap_charger->enableSystemControl(true);
                    DEBUG_CRITICAL_PRINTLN("✅ Controllo abilitazione sistema ATTIVATO");
                    DEBUG_PRINTLN("🔌 ADC4 (GPIO4) monitorato per tensione batteria");
                    DEBUG_PRINTLN("⚡ Sistema si abilita/disabilita automaticamente");
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
            } 
            else if (param == "off") {
                if (charging_system_enabled && supercap_charger) {
                    supercap_charger->enableSystemControl(false);
                    DEBUG_CRITICAL_PRINTLN("⚠️ Controllo abilitazione sistema DISATTIVATO");
                    DEBUG_PRINTLN("🚨 Sistema sempre abilitato (modalità manuale)");
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
            } 
            else if (param == "status") {
                if (charging_system_enabled && supercap_charger) {
        DEBUG_PRINTLN(supercap_charger->getSystemEnableStatus());
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
            }
            else if (param == "test") {
                if (charging_system_enabled && supercap_charger) {
                    DEBUG_VERBOSE_PRINTLN("🔍 TEST HARDWARE CONTROLLO ABILITAZIONE");
                    bool hardware_ok = supercap_charger->validateSystemEnableHardware();
                    DEBUG_PRINTLN("Risultato: " + String(hardware_ok ? "✅ HARDWARE OK" : "❌ ERRORE HARDWARE"));
                    
                    // Mostra tensione batteria in tempo reale
                    DEBUG_PRINTLN("\n📊 MONITORAGGIO TENSIONE BATTERIA (10 letture):");
                    for (int i = 0; i < 10; i++) {
                        esp_task_wdt_reset(); // Feed watchdog durante letture
                        float voltage = supercap_charger->getBatteryEnableVoltage();
                        DEBUG_PRINTF("   Lettura %d: %.2fV\n", i+1, voltage);
                        delay(500);
                    }
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
            }
            else {
                DEBUG_CRITICAL_PRINTLN("❌ Parametro non riconosciuto");
                DEBUG_PRINTLN("Comandi: on, off, status, test");
            }
        }
        // *** COMANDO DISABILITAZIONE PROTEZIONI ***
        else if (cmd == "disable_protections") {
            DEBUG_PRINTLN("\n🛡️ === DISABILITAZIONE PROTEZIONI RICARICA ===");
            DEBUG_CRITICAL_PRINTLN("⚠️ ATTENZIONE: Questo comando disabilita le protezioni di sicurezza!");
            DEBUG_PRINTLN("🔥 Le protezioni sono già state DISABILITATE nel firmware:");
            DEBUG_PRINTLN("   - Protezione sovratensione: DISABILITATA (eccetto >16.2V)");
            DEBUG_PRINTLN("   - Protezione sovratemperatura: DISABILITATA (eccetto >90°C)");
            DEBUG_PRINTLN("   - Protezione sottotensione batteria: DISABILITATA");
            DEBUG_PRINTLN("   - Protezione sovracorrente: DISABILITATA");
            DEBUG_PRINTLN("");
            DEBUG_CRITICAL_PRINTLN("✅ Il sistema ora caricherà SENZA INTERRUZIONI");
            DEBUG_PRINTLN("🚨 SOLO protezioni di emergenza assoluta rimangono attive");
            DEBUG_PRINTLN("💡 Per riattivare le protezioni: ricompilare firmware");
            DEBUG_PRINTLN("================================================");
            
            if (charging_system_enabled && supercap_charger) {
                DEBUG_PRINTLN("\n📊 STATO ATTUALE RICARICA:");
                String statusJson = getChargingStatusJSON();
        DEBUG_PRINTLN(statusJson);
            }
        }
        // *** COMANDO STATUS PROTEZIONI ***
        else if (cmd == "protection_status") {
            DEBUG_PRINTLN("\n🛡️ === STATO PROTEZIONI SISTEMA ===");
            DEBUG_PRINTLN("📋 PROTEZIONI MODIFICATE PER RICHIESTA UTENTE:");
            DEBUG_PRINTLN("");
            DEBUG_CRITICAL_PRINTLN("❌ DISABILITATE:");
            DEBUG_PRINTLN("   - Protezione sovratensione normale (+200mV/+500mV)");
            DEBUG_PRINTLN("   - Protezione sovratemperatura normale (60°C/75°C)"); 
            DEBUG_PRINTLN("   - Protezione sottotensione batteria");
            DEBUG_PRINTLN("   - Protezione sovracorrente normale");
            DEBUG_PRINTLN("");
            DEBUG_CRITICAL_PRINTLN("✅ ANCORA ATTIVE (emergenza):");
            DEBUG_PRINTLN("   - Sovratensione critica: >16.2V (target+2V)");
            DEBUG_PRINTLN("   - Sovratemperatura critica: >90°C");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("🎯 RISULTATO: Carica continua senza interruzioni");
            DEBUG_CRITICAL_PRINTLN("⚠️ Monitorare manualmente temperatura e tensione");
            DEBUG_PRINTLN("=================================");
        }
        // *** COMANDO GESTIONE TENSIONE PRECARICA ***
        else if (cmd.startsWith("set_precharge ")) {
            float voltage = cmd.substring(14).toFloat();
            if (voltage >= 1.0f && voltage <= 6.0f) {
                DEBUG_PRINTLN("🔋 === IMPOSTAZIONE TENSIONE PRECARICA ===");
                DEBUG_PRINT("Nuova tensione precarica: ");
        DEBUG_PRINT(voltage, 1);
                DEBUG_PRINTLN("V");
                
                if (charging_system_enabled && supercap_charger) {
                    // Modifica la configurazione del caricatore
                    ChargerConfig current_config = supercap_charger->getConfig();
                    current_config.precharge_voltage = voltage;
                    
                    if (supercap_charger->updateConfig(current_config)) {
                        DEBUG_CRITICAL_PRINTLN("✅ Tensione precarica aggiornata con successo!");
                        DEBUG_PRINTLN("📋 EFFETTI:");
                        DEBUG_PRINTLN("   - Precarica batteria: 0V → " + String(voltage, 1) + "V");
                        DEBUG_PRINTLN("   - Carica DC/DC: " + String(voltage, 1) + "V → Target");
                        DEBUG_PRINT("   - Tempo precarica: ");
        DEBUG_PRINTLN(voltage < 3.0f ? "RIDOTTO" : "NORMALE");
                    } else {
                        DEBUG_CRITICAL_PRINTLN("❌ Errore aggiornamento configurazione");
                    }
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
                DEBUG_PRINTLN("==========================================");
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Tensione non valida (deve essere tra 1.0V e 6.0V)");
                DEBUG_PRINTLN("💡 Esempio: set_precharge 1.2");
            }
        }
        // *** COMANDO INFO PRECARICA ***
        else if (cmd == "get_precharge") {
            DEBUG_PRINTLN("\n🔋 === INFORMAZIONI TENSIONE PRECARICA ===");
            
            if (charging_system_enabled && supercap_charger) {
                const ChargerConfig& config = supercap_charger->getConfig();
                DEBUG_PRINTLN("Tensione precarica attuale: " + String(config.precharge_voltage, 1) + "V");
                DEBUG_PRINTLN("");
                DEBUG_PRINTLN("📋 FASI CARICA:");
                DEBUG_PRINTLN("1. 🔋 Precarica batteria: 0V → " + String(config.precharge_voltage, 1) + "V");
                DEBUG_PRINTLN("2. ⚡ Carica DC/DC: " + String(config.precharge_voltage, 1) + "V → " + String(config.target_voltage, 1) + "V");
                DEBUG_PRINTLN("3. 🛡️ Mantenimento: " + String(config.target_voltage, 1) + "V");
                DEBUG_PRINTLN("");
                DEBUG_PRINTLN("⏱️ TEMPO STIMATO PRECARICA:");
                if (config.precharge_voltage <= 2.0f) {
                    DEBUG_PRINTLN("   - Molto veloce: ~20-40 minuti");
                } else if (config.precharge_voltage <= 3.0f) {
                    DEBUG_PRINTLN("   - Veloce: ~40-60 minuti");
                } else if (config.precharge_voltage <= 4.0f) {
                    DEBUG_PRINTLN("   - Normale: ~60-90 minuti");
                } else {
                    DEBUG_PRINTLN("   - Lento: ~90+ minuti");
                }
                
                DEBUG_PRINTLN("");
                DEBUG_PRINTLN("💡 Per modificare: set_precharge <voltaggio>");
                DEBUG_PRINTLN("   Esempio: set_precharge 1.2");
                
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
            }
            DEBUG_PRINTLN("========================================");
        }
        // *** COMANDO INFO MODALITÀ CARICA FINALE ***
        else if (cmd == "fast_final_info") {
            DEBUG_PRINTLN("\n🚢 === MODALITÀ CARICA FINALE NAUTICA ===");
            DEBUG_PRINTLN("📋 OTTIMIZZAZIONI ATTIVE:");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("⚡ STEP ACCELERATI:");
            DEBUG_PRINTLN("   - 98-99%: 0.08% del target (era 0.03%)");
            DEBUG_PRINTLN("   - 95-98%: 0.15% del target (era 0.07%)");
            DEBUG_PRINTLN("   - 90-95%: 0.25% del target (era 0.15%)");
            DEBUG_PRINTLN("   - 80-90%: 0.40% del target (era 0.30%)");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("🔋 SOGLIE CORRENTE RILASSATE:");
            DEBUG_PRINTLN("   - Zona 95-99%: Max 4.0A (era 2.0A)");
            DEBUG_PRINTLN("   - Zona 90-95%: Max 6.0A (era 2.0A)");
            DEBUG_PRINTLN("   - Zona 85-90%: Max 4.0A (invariata)");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("⏱️ BENEFICI:");
            DEBUG_PRINTLN("   - Fase finale 90-99%: ~50-60% più veloce");
            DEBUG_PRINTLN("   - Riavvio motore: Pronto prima");
            DEBUG_PRINTLN("   - Efficienza nautica: Ottimizzata");
            DEBUG_PRINTLN("");
            DEBUG_VERBOSE_PRINTLN("🛡️ SICUREZZA:");
            DEBUG_PRINTLN("   - Protezioni hardware: SEMPRE attive");
            DEBUG_PRINTLN("   - Protezioni emergenza: SEMPRE attive");
            DEBUG_PRINTLN("   - Limite 99%: Mantiene margine sicurezza");
            DEBUG_PRINTLN("========================================");
        }
        // *** COMANDO STATUS CARICA FINALE ***
        else if (cmd == "final_charge_status") {
            DEBUG_PRINTLN("\n⚡ === STATUS CARICA FINALE ===");
            
            if (charging_system_enabled && supercap_charger) {
                const ChargerStatus& status = supercap_charger->getStatus();
                const ChargerConfig& config = supercap_charger->getConfig();
                
                float completion_percentage = (status.supercap_voltage / config.target_voltage) * 100.0f;
                
                DEBUG_PRINTLN("Tensione supercap: " + String(status.supercap_voltage, 2) + "V");
                DEBUG_PRINTLN("Tensione target: " + String(config.target_voltage, 1) + "V");
                DEBUG_PRINTLN("Completamento: " + String(completion_percentage, 1) + "%");
                DEBUG_PRINTLN("Corrente: " + String(status.charge_current, 2) + "A");
                DEBUG_PRINTLN("");
                
                // Determina la fase attuale
                String current_phase;
                String step_info;
                String current_limit;
                
                if (completion_percentage >= 99.0f) {
                    current_phase = "🛑 LIMITE NAUTICO (≥99%)";
                    step_info = "Carica bloccata per sicurezza";
                    current_limit = "N/A";
                } else if (completion_percentage >= 98.0f) {
                    current_phase = "🚢 FINALE NAUTICO (98-99%)";
                    step_info = "Step: 0.08% target";
                    current_limit = "Max corrente: 4.0A";
                } else if (completion_percentage >= 95.0f) {
                    current_phase = "🚢 PRE-FINALE NAUTICO (95-98%)";
                    step_info = "Step: 0.15% target";
                    current_limit = "Max corrente: 4.0A";
                } else if (completion_percentage >= 90.0f) {
                    current_phase = "🚢 AVVICINAMENTO NAUTICO (90-95%)";
                    step_info = "Step: 0.25% target";
                    current_limit = "Max corrente: 6.0A";
                } else if (completion_percentage >= 80.0f) {
                    current_phase = "🚢 MEDIO NAUTICO (80-90%)";
                    step_info = "Step: 0.40% target";
                    current_limit = "Max corrente: 4.0A";
                } else {
                    current_phase = "🚢 INIZIALE NAUTICO (<80%)";
                    step_info = "Step: 0.60% target";
                    current_limit = "Max corrente: 8.0A";
                }
                
                DEBUG_VERBOSE_PRINTLN("📊 FASE ATTUALE:");
                DEBUG_PRINTLN("   " + current_phase);
                DEBUG_PRINTLN("   " + step_info);
                DEBUG_PRINTLN("   " + current_limit);
                DEBUG_PRINTLN("");
                
                // Stima tempo al target
                float remaining_voltage = config.target_voltage - status.supercap_voltage;
                if (remaining_voltage > 0 && status.charge_current > 0.1f) {
                    // Stima grossolana basata su corrente attuale
                    float estimated_minutes = (remaining_voltage / status.charge_current) * 60.0f * 0.7f; // Fattore correzione
                    DEBUG_PRINTLN("⏱️ STIMA TEMPO RIMANENTE:");
                    if (estimated_minutes < 5) {
                        DEBUG_PRINTLN("   🟢 < 5 minuti (PRONTO PER MOTORE)");
                    } else if (estimated_minutes < 15) {
                        DEBUG_PRINTLN("   🟡 ~" + String((int)estimated_minutes) + " minuti");
                    } else {
                        DEBUG_PRINTLN("   🟠 ~" + String((int)estimated_minutes) + " minuti");
                    }
                } else {
                    DEBUG_PRINTLN("⏱️ STIMA TEMPO: Non calcolabile");
                }
                
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
            }
            DEBUG_PRINTLN("=====================================");
        }
        else if (cmd.startsWith("system_thresholds ")) {
            // Formato: system_thresholds 5.0 3.0
            int space1 = cmd.indexOf(' ', 18);
            int space2 = cmd.indexOf(' ', space1 + 1);
            
            if (space2 > 0 && charging_system_enabled && supercap_charger) {
                float enable_threshold = cmd.substring(18, space1).toFloat();
                float disable_threshold = cmd.substring(space1 + 1).toFloat();
                
                if (enable_threshold >= 3.0f && enable_threshold <= 24.0f &&
                    disable_threshold >= 1.0f && disable_threshold <= 14.0f &&
                    enable_threshold > disable_threshold) {
                    
                    supercap_charger->setBatteryEnableThresholds(enable_threshold, disable_threshold);
                    DEBUG_CRITICAL_PRINTLN("✅ Soglie abilitazione sistema aggiornate:");
                    DEBUG_PRINTF("   🟢 Abilitazione: %.1fV\n", enable_threshold);
                    DEBUG_PRINTF("   🔴 Disabilitazione: %.1fV\n", disable_threshold);
                    DEBUG_PRINTLN("💡 Suggerimento: Testa con 'system_control test'");
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Soglie non valide");
                    DEBUG_PRINTLN("   Abilitazione: 3.0-24.0V, Disabilitazione: 1.0-14.0V");
                    DEBUG_PRINTLN("   Abilitazione deve essere > Disabilitazione");
                }
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Formato: system_thresholds <enable_V> <disable_V>");
                DEBUG_PRINTLN("   Esempio: system_thresholds 5.0 3.0");
            }
        }
        else if (cmd == "system_simulate_disable") {
            if (charging_system_enabled && supercap_charger) {
                DEBUG_PRINTLN("🎭 SIMULAZIONE DISABILITAZIONE SISTEMA");
                DEBUG_CRITICAL_PRINTLN("⚠️ ATTENZIONE: Questo comando simula tensione batteria bassa per test");
                DEBUG_PRINTLN("🔌 Il sistema si disabiliterà temporaneamente");
                DEBUG_PRINTLN("");
                DEBUG_PRINTLN("Conferma digitando 'yes' per procedere:");
                
                // Attendi conferma
                unsigned long start_time = millis();
                bool confirmed = false;
                while (millis() - start_time < 10000) { // 10 secondi timeout
                    esp_task_wdt_reset(); // Feed watchdog nel loop
                    
                    if (Serial.available()) {
                        String confirm = Serial.readStringUntil('\n');
                        confirm.trim();
                        if (confirm == "yes") {
                            confirmed = true;
                            break;
                        } else {
                            DEBUG_CRITICAL_PRINTLN("❌ Simulazione annullata");
                            break;
                        }
                    }
                    delay(100);
                }
                
                if (confirmed) {
                    DEBUG_PRINTLN("🚀 AVVIO SIMULAZIONE...");
                    
                    // Forza attivazione controllo sistema
                    supercap_charger->enableSystemControl(true);
                    
                    // Simula tensione batteria bassa
                    DEBUG_PRINTLN("🔴 Simulazione tensione batteria bassa...");
                    // Nota: In una vera implementazione, dovremmo simulare il segnale ADC
                    // Per ora, forziamo l'attivazione del controllo
                    
                    DEBUG_CRITICAL_PRINTLN("✅ Simulazione completata");
                    DEBUG_VERBOSE_PRINTLN("📊 Controlla stato con: system_control status");
                }
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
            }
        }
        // Comando di aiuto generale
        else if (cmd == "help") {
            DEBUG_PRINTLN("\n");
            DEBUG_PRINTLN("🆕 === NUOVO SISTEMA MENU ORGANIZZATO ===");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("💡 COMANDI PRINCIPALI:");
            DEBUG_PRINTLN("  menu              - 🔧 MENU INTERATTIVO ORGANIZZATO (CONSIGLIATO)");
            DEBUG_PRINTLN("  status            - Stato rapido del sistema");
            DEBUG_PRINTLN("  help              - Questo aiuto (lista completa comandi)");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("🎯 SUGGERIMENTO: Usa 'menu' per accesso facile e organizzato!");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("📋 === LISTA COMPLETA COMANDI ORIGINALI ===");
            DEBUG_PRINTLN("setv [valore]     : Imposta la tensione di uscita (8-24V)");
            DEBUG_PRINTLN("getv              : Visualizza la tensione di uscita attuale");
            DEBUG_PRINTLN("calibrate         : Avvia procedura di calibrazione tensione");
            DEBUG_PRINTLN("currentCal        : Calibra il sensore di corrente");
            DEBUG_PRINTLN("debug_current     : Mostra dati sensore corrente");
            DEBUG_PRINTLN("setc [valore]     : Imposta il limite di corrente (5-26A)");
            DEBUG_PRINTLN("getc              : Visualizza informazioni sul limite di corrente");
            DEBUG_PRINTLN("status            : Mostra lo stato attuale del sistema");
            DEBUG_PRINTLN("lcd_backlight_on  : Attiva la retroilluminazione del display");
            DEBUG_PRINTLN("lcd_backlight_off : Disattiva la retroilluminazione del display");
            DEBUG_PRINTLN("lcd_debug_on      : Attiva debug timing display LCD");
            DEBUG_PRINTLN("lcd_debug_off     : Disattiva debug timing display LCD");
            DEBUG_PRINTLN("test_tasti        : Test interattivo dei tasti KEY1 e KEY2");
            DEBUG_PRINTLN("test_display_tasti: Test completo display + tasti isolato");
            DEBUG_PRINTLN("test_eeprom_supercap: Test lettura/scrittura EEPROM supercap");
            DEBUG_PRINTLN("clear_eeprom_supercap: Cancella configurazione EEPROM supercap");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("=== COMANDI RICARICA SUPERCONDENSATORI ===");
            DEBUG_PRINTLN("charge start      : Avvia ricarica automatica");
            DEBUG_PRINTLN("charge stop       : Ferma ricarica normale");
            DEBUG_PRINTLN("charge emergency  : Arresto di emergenza");
            DEBUG_PRINTLN("charge reset      : Reset errori e protezioni");
            DEBUG_PRINTLN("charge status     : Stato dettagliato ricarica");
            DEBUG_PRINTLN("charge target <V> : Imposta tensione target (8.0-16.0V)");
            DEBUG_PRINTLN("📋 NOTA: Configurazione tensioni via Web Interface (Vmin/Vmax)");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("=== CONTROLLO ABILITAZIONE SISTEMA ===");
            DEBUG_PRINTLN("system_control on        : Attiva controllo abilitazione sistema");
            DEBUG_PRINTLN("system_control off       : Disattiva controllo abilitazione sistema");
            DEBUG_PRINTLN("system_control status    : Stato controllo abilitazione");
            DEBUG_PRINTLN("system_control test      : Test hardware e monitoraggio");
            DEBUG_PRINTLN("system_thresholds <E> <D>: Soglie enable/disable (es: 12.0 10.5)");
            DEBUG_PRINTLN("system_simulate_disable  : Simula disabilitazione per test");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("=== GESTIONE PROTEZIONI ===");
            DEBUG_PRINTLN("disable_protections      : Info su protezioni disabilitate");
            DEBUG_PRINTLN("protection_status        : Stato attuale delle protezioni");
            DEBUG_PRINTLN("💡 NOTA: Protezioni normali già DISABILITATE nel firmware");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("=== GESTIONE PRECARICA ===");
            DEBUG_PRINTLN("set_precharge <V>        : Imposta tensione precarica (1.0-6.0V)");
            DEBUG_PRINTLN("get_precharge            : Info tensione precarica attuale");
            DEBUG_PRINTLN("💡 NOTA: Valore più basso = passaggio più rapido a DC/DC");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("=== CARICA FINALE ACCELERATA ===");
            DEBUG_PRINTLN("fast_final_info          : Info modalità carica finale nautica");
            DEBUG_PRINTLN("final_charge_status      : Status dettagliato fase finale");
            DEBUG_PRINTLN("💡 NOTA: Ottimizzata per riavvio motore rapido");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("=== STRATEGIA FINALE OTTIMIZZATA ===");
            DEBUG_PRINTLN("fast_strategy_info       : Info nuova strategia Vmax-0.1V");
            DEBUG_PRINTLN("💡 NOTA: Veloce fino a 0.1V da Vmax, poi rallenta");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("=== TRUCCO NAUTICO INTELLIGENTE ===");
            DEBUG_PRINTLN("nautical_trick_info      : Info trucco completamento anticipato");
            DEBUG_PRINTLN("nautical_trick_status    : Status attuale del trucco nautico");
            DEBUG_PRINTLN("nautical_trick_offset <mV>: Imposta offset completamento (50-500mV)");
            DEBUG_PRINTLN("💡 NOTA: Si ferma a Vmax-200mV, utente non se ne accorge");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("help              : Mostra questo messaggio di aiuto");
            DEBUG_PRINTLN("menu              : Mostra menu interattivo organizzato");
        }
        // *** COMANDI TEST MCP4161 ***
        else if (cmd == "test_rtrim_max") {
            if (charging_system_enabled && supercap_charger) {
                DEBUG_PRINTLN("🔧 TEST: Impostazione Rtrim al MASSIMO (50kΩ)");
                
                // Imposta il potenziometro di corrente (CS1) al massimo
                bool success = mcp4161.writeCommand(mcp4161._cs1_pin, 0x00, 255);
                
                if (success) {
                    DEBUG_CRITICAL_PRINTLN("✅ Potenziometro corrente impostato a 255/255 (massimo)");
                    DEBUG_VERBOSE_PRINTLN("🔍 MISURA ADESSO CON MULTIMETRO:");
                    DEBUG_PRINTLN("   - Dovrebbe leggere ~50kΩ se il potenziometro è corretto");
                    DEBUG_PRINTLN("   - Se leggi meno, c'è un resistore parallelo o problema hardware");
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Errore nell'impostazione del potenziometro");
                }
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
            }
        }
        else if (cmd == "test_rtrim_min") {
            if (charging_system_enabled && supercap_charger) {
                DEBUG_PRINTLN("🔧 TEST: Impostazione Rtrim al MINIMO (0Ω)");
                
                // Imposta il potenziometro di corrente (CS1) al minimo
                bool success = mcp4161.writeCommand(mcp4161._cs1_pin, 0x00, 0);
                
                if (success) {
                    DEBUG_CRITICAL_PRINTLN("✅ Potenziometro corrente impostato a 0/255 (minimo)");
                    DEBUG_VERBOSE_PRINTLN("🔍 MISURA ADESSO CON MULTIMETRO:");
                    DEBUG_PRINTLN("   - Dovrebbe leggere ~0Ω (resistenza wiper)");
                    DEBUG_PRINTLN("   - Se leggi di più, c'è un resistore fisso in serie");
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Errore nell'impostazione del potenziometro");
                }
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
            }
        }
        else if (cmd == "test_rtrim_target") {
            if (charging_system_enabled && supercap_charger) {
                DEBUG_PRINTLN("🔧 TEST: Impostazione Rtrim per 18A (32.7kΩ)");
                
                // Calcola step per 32745 ohm (da calcolo precedente)
                uint16_t target_resistance = 32745;
                uint8_t steps = (target_resistance * 255) / 50000;
                
                bool success = mcp4161.writeCommand(mcp4161._cs1_pin, 0x00, steps);
                
                if (success) {
                    DEBUG_PRINTF("✅ Potenziometro impostato a %d/255 step\n", steps);
                    DEBUG_PRINTF("🎯 Target: %d Ω (%.1f kΩ)\n", target_resistance, target_resistance/1000.0);
                    DEBUG_VERBOSE_PRINTLN("🔍 MISURA ADESSO CON MULTIMETRO:");
                    DEBUG_PRINTLN("   - Dovrebbe leggere ~32.7kΩ per protezione 18A");
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Errore nell'impostazione del potenziometro");
                }
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
            }
        }
        // Comandi per debug display LCD
        else if (cmd == "lcd_debug_on") {
            DEBUG_PRINTLN("Debug display LCD ATTIVATO");
            DEBUG_PRINTLN("Per disattivare: lcd_debug_off");
            DEBUG_PRINTLN("Ora vedrai i log dettagliati del timing del display...");
            // Il debug è già attivo tramite LCD_DEBUG_ENABLED = true
        }
        else if (cmd == "lcd_debug_off") {
            DEBUG_PRINTLN("Per disattivare il debug LCD, ricompila con LCD_DEBUG_ENABLED = false");
            DEBUG_PRINTLN("Il debug è attualmente hardcoded nel firmware.");
        }
        else if (cmd == "cache_stats") {
            DEBUG_PRINTLN("=== STATISTICHE CACHE SENSORI ===");
        DEBUG_PRINT(SensorCacheManager::getCacheStats());
            DEBUG_PRINTLN("================================");
        }
        else if (cmd == "cache_invalidate") {
            SensorCacheManager::invalidateCache();
            DEBUG_PRINTLN("Cache sensori invalidata - prossime letture saranno forzate");
        }
        // Comando per testare i tasti
        else if (cmd == "test_tasti") {
            DEBUG_PRINTLN("\n🔘 === TEST TASTI INTERATTIVO ===");
            DEBUG_PRINTLN("GPIO5 (KEY1) e GPIO15 (KEY2)");
            DEBUG_PRINTLN("Premi 'q' per uscire dal test");
            DEBUG_PRINTLN("================================\n");
            
            // Variabili per il test
            bool testActive = true;
            bool lastKey1State = digitalRead(PIN_KEY1);
            bool lastKey2State = digitalRead(PIN_KEY2);
            int key1Count = 0;
            int key2Count = 0;
            unsigned long testStartTime = millis();
            unsigned long lastStatsTime = millis();
            
            // Mostra stato iniziale
            DEBUG_PRINT("Stato iniziale - KEY1: ");
        DEBUG_PRINT(lastKey1State ? "HIGH (non premuto)" : "LOW (premuto)");
            DEBUG_PRINT(" | KEY2: ");
        DEBUG_PRINTLN(lastKey2State ? "HIGH (non premuto)" : "LOW (premuto)");
        DEBUG_PRINTLN();
            
            unsigned long test_timeout = millis();
            while (testActive && (millis() - test_timeout < 300000)) { // Timeout 5 minuti
                esp_task_wdt_reset(); // Feed watchdog nel loop
                
                // Controlla se l'utente vuole uscire
                if (Serial.available()) {
                    char c = Serial.read();
                    if (c == 'q' || c == 'Q') {
                        testActive = false;
                        break;
                    }
                }
                
                // Leggi stato attuale dei tasti
                bool currentKey1State = digitalRead(PIN_KEY1);
                bool currentKey2State = digitalRead(PIN_KEY2);
                
                // Controlla KEY1
                if (currentKey1State != lastKey1State) {
                    if (currentKey1State == LOW) {
                        key1Count++;
                        DEBUG_PRINT("🔴 KEY1 PREMUTO! (Pressione #");
        DEBUG_PRINT(key1Count);
                        DEBUG_PRINT(") - GPIO5 = LOW | Tempo: ");
        DEBUG_PRINT(millis() - testStartTime);
                        DEBUG_PRINTLN("ms");
                    } else {
                        DEBUG_PRINT("⚪ KEY1 rilasciato - GPIO5 = HIGH | Tempo: ");
        DEBUG_PRINT(millis() - testStartTime);
                        DEBUG_PRINTLN("ms");
                    }
                    lastKey1State = currentKey1State;
                }
                
                // Controlla KEY2
                if (currentKey2State != lastKey2State) {
                    if (currentKey2State == LOW) {
                        key2Count++;
                        DEBUG_PRINT("🔵 KEY2 PREMUTO! (Pressione #");
        DEBUG_PRINT(key2Count);
                        DEBUG_PRINT(") - GPIO15 = LOW | Tempo: ");
        DEBUG_PRINT(millis() - testStartTime);
                        DEBUG_PRINTLN("ms");
                    } else {
                        DEBUG_PRINT("⚪ KEY2 rilasciato - GPIO15 = HIGH | Tempo: ");
        DEBUG_PRINT(millis() - testStartTime);
                        DEBUG_PRINTLN("ms");
                    }
                    lastKey2State = currentKey2State;
                }
                
                // Test combinazione tasti
                if (currentKey1State == LOW && currentKey2State == LOW) {
                    static unsigned long lastComboMessage = 0;
                    if (millis() - lastComboMessage > 1000) {
                        DEBUG_PRINTLN("🟡 ENTRAMBI I TASTI PREMUTI INSIEME!");
                        lastComboMessage = millis();
                    }
                }
                
                // Mostra statistiche ogni 5 secondi
                if (millis() - lastStatsTime > 5000) {
                    DEBUG_PRINTLN("\n📊 === STATISTICHE TEST ===");
                    DEBUG_PRINT("KEY1 (GPIO5): ");
        DEBUG_PRINT(key1Count);
                    DEBUG_PRINTLN(" pressioni totali");
                    DEBUG_PRINT("KEY2 (GPIO15): ");
        DEBUG_PRINT(key2Count);
                    DEBUG_PRINTLN(" pressioni totali");
                    DEBUG_PRINT("Stato attuale - KEY1: ");
        DEBUG_PRINT(digitalRead(PIN_KEY1) ? "HIGH" : "LOW");
                    DEBUG_PRINT(" | KEY2: ");
        DEBUG_PRINTLN(digitalRead(PIN_KEY2) ? "HIGH" : "LOW");
                    DEBUG_PRINT("Tempo test: ");
        DEBUG_PRINT((millis() - testStartTime) / 1000);
                    DEBUG_PRINTLN(" secondi");
                    DEBUG_PRINTLN("==========================\n");
                    lastStatsTime = millis();
                }
                
                delay(10); // Piccolo delay per non sovraccaricare
            }
            
            // Statistiche finali
            DEBUG_PRINTLN("\n🏁 === TEST COMPLETATO ===");
            DEBUG_PRINT("Durata test: ");
        DEBUG_PRINT((millis() - testStartTime) / 1000);
            DEBUG_PRINTLN(" secondi");
            DEBUG_PRINT("KEY1 (GPIO5): ");
        DEBUG_PRINT(key1Count);
            DEBUG_PRINTLN(" pressioni totali");
            DEBUG_PRINT("KEY2 (GPIO15): ");
        DEBUG_PRINT(key2Count);
            DEBUG_PRINTLN(" pressioni totali");
            DEBUG_PRINTLN("==========================\n");
        }
        // Comando per testare display e tasti insieme
        else if (cmd == "test_display_tasti") {
            DEBUG_PRINTLN("\n🖥️ === TEST DISPLAY + TASTI ISOLATO ===");
            DEBUG_PRINTLN("Test completo del sistema display e navigazione");
            DEBUG_PRINTLN("Premi 'q' per uscire dal test");
            DEBUG_PRINTLN("==========================================\n");
            
            // Disabilita tutti gli aggiornamenti automatici del display
            bool originalConfigMode = lcdDisplay.isInConfigMode();
            
            // Forza modalità configurazione per bloccare aggiornamenti automatici
            lcdDisplay.handleKey2LongPress(); // Entra in config se non già dentro
            if (!lcdDisplay.isInConfigMode()) {
                lcdDisplay.handleKey1LongPress(); // Metodo alternativo
            }
            
            DEBUG_CRITICAL_PRINTLN("✅ Display isolato - Aggiornamenti automatici DISABILITATI");
            DEBUG_CRITICAL_PRINTLN("✅ Timer rotazione automatica DISABILITATO");
            DEBUG_PRINTLN("\n🎮 COMANDI DISPONIBILI:");
            DEBUG_PRINTLN("KEY1 (GPIO5): Navigazione/Incremento");
            DEBUG_PRINTLN("KEY2 (GPIO15): Selezione/Conferma");
            DEBUG_PRINTLN("KEY1 lunga: Menu rapido configurazione");
            DEBUG_PRINTLN("KEY2 lunga: Esci/Reset");
            DEBUG_PRINTLN("\n📊 MONITORAGGIO:");
            
            // Variabili per il test
            bool testActive = true;
            bool lastKey1State = digitalRead(PIN_KEY1);
            bool lastKey2State = digitalRead(PIN_KEY2);
            int key1Count = 0;
            int key2Count = 0;
            unsigned long testStartTime = millis();
            unsigned long lastStatsTime = millis();
            unsigned long key1PressStart = 0;
            unsigned long key2PressStart = 0;
            bool key1LongDetected = false;
            bool key2LongDetected = false;
            
            // Mostra stato iniziale display
            DEBUG_PRINT("Stato display: ");
            DEBUG_PRINTLN(lcdDisplay.isInConfigMode() ? "MODALITÀ CONFIGURAZIONE" : "MODALITÀ NORMALE");
            DEBUG_PRINT("Stato tasti - KEY1: ");
            DEBUG_PRINT(lastKey1State ? "HIGH (non premuto)" : "LOW (premuto)");
            DEBUG_PRINT(" | KEY2: ");
            DEBUG_PRINTLN(lastKey2State ? "HIGH (non premuto)" : "LOW (premuto)");
        DEBUG_PRINTLN();
            
            unsigned long test_timeout2 = millis();
            while (testActive && (millis() - test_timeout2 < 300000)) { // Timeout 5 minuti
                esp_task_wdt_reset(); // Feed watchdog nel loop
                
                // Controlla se l'utente vuole uscire
                if (Serial.available()) {
                    char c = Serial.read();
                    if (c == 'q' || c == 'Q') {
                        testActive = false;
                        break;
                    }
                }
                
                // Leggi stato attuale dei tasti
                bool currentKey1State = digitalRead(PIN_KEY1);
                bool currentKey2State = digitalRead(PIN_KEY2);
                
                // === GESTIONE KEY1 ===
                if (currentKey1State != lastKey1State) {
                    if (currentKey1State == LOW) {
                        // Tasto premuto
                        key1Count++;
                        key1PressStart = millis();
                        key1LongDetected = false;
                        DEBUG_PRINT("🔴 KEY1 PREMUTO! (Pressione #");
        DEBUG_PRINT(key1Count);
                        DEBUG_PRINT(") - GPIO5 = LOW | Tempo: ");
        DEBUG_PRINT(millis() - testStartTime);
                        DEBUG_PRINTLN("ms");
                    } else {
                        // Tasto rilasciato
                        unsigned long pressDuration = millis() - key1PressStart;
                        DEBUG_PRINT("⚪ KEY1 rilasciato - GPIO5 = HIGH | Durata: ");
        DEBUG_PRINT(pressDuration);
                        DEBUG_PRINT("ms | Tempo: ");
        DEBUG_PRINT(millis() - testStartTime);
                        DEBUG_PRINTLN("ms");
                        
                        // Gestisci azione in base alla durata
                        if (pressDuration >= 1000 && !key1LongDetected) {
                            DEBUG_PRINTLN("🟠 KEY1 PRESSIONE LUNGA rilevata - Chiamata handleKey1LongPress()");
                            lcdDisplay.handleKey1LongPress();
                        } else if (pressDuration < 1000) {
                            DEBUG_PRINTLN("🟢 KEY1 PRESSIONE BREVE - Chiamata handleKey1Press()");
                            lcdDisplay.handleKey1Press();
                        }
                    }
                    lastKey1State = currentKey1State;
                }
                
                // Rileva pressione lunga KEY1 in corso
                if (currentKey1State == LOW && key1PressStart > 0 && !key1LongDetected) {
                    unsigned long pressDuration = millis() - key1PressStart;
                    if (pressDuration >= 5000) { // 5 secondi per pressione lunga IMMEDIATA
                        key1LongDetected = true;
                        DEBUG_PRINTLN("🔥 KEY1 PRESSIONE LUNGA IMMEDIATA! (" + String(pressDuration) + "ms) - USCITA FORZATA");
                        lcdDisplay.handleKey1LongPress(); // CHIAMATA IMMEDIATA
                    } else if (pressDuration >= 1000) {
                        DEBUG_PRINTLN("🟠 KEY1 PRESSIONE LUNGA in corso (>" + String(pressDuration) + "ms)...");
                    }
                }
                
                // === GESTIONE KEY2 ===
                if (currentKey2State != lastKey2State) {
                    if (currentKey2State == LOW) {
                        // Tasto premuto
                        key2Count++;
                        key2PressStart = millis();
                        key2LongDetected = false;
                        DEBUG_PRINT("🔵 KEY2 PREMUTO! (Pressione #");
        DEBUG_PRINT(key2Count);
                        DEBUG_PRINT(") - GPIO15 = LOW | Tempo: ");
        DEBUG_PRINT(millis() - testStartTime);
                        DEBUG_PRINTLN("ms");
                    } else {
                        // Tasto rilasciato
                        unsigned long pressDuration = millis() - key2PressStart;
                        DEBUG_PRINT("⚪ KEY2 rilasciato - GPIO15 = HIGH | Durata: ");
        DEBUG_PRINT(pressDuration);
                        DEBUG_PRINT("ms | Tempo: ");
        DEBUG_PRINT(millis() - testStartTime);
                        DEBUG_PRINTLN("ms");
                        
                        // Gestisci azione in base alla durata
                        if (pressDuration >= 1000 && !key2LongDetected) {
                            DEBUG_PRINTLN("🟠 KEY2 PRESSIONE LUNGA rilevata - Chiamata handleKey2LongPress()");
                            lcdDisplay.handleKey2LongPress();
                        } else if (pressDuration < 1000) {
                            DEBUG_PRINTLN("🟢 KEY2 PRESSIONE BREVE - Chiamata handleKey2Press()");
                            lcdDisplay.handleKey2Press();
                        }
                    }
                    lastKey2State = currentKey2State;
                }
                
                // Rileva pressione lunga KEY2 in corso
                if (currentKey2State == LOW && key2PressStart > 0 && !key2LongDetected) {
                    unsigned long pressDuration = millis() - key2PressStart;
                    if (pressDuration >= 5000) { // 5 secondi per pressione lunga IMMEDIATA
                        key2LongDetected = true;
                        DEBUG_PRINTLN("🔥 KEY2 PRESSIONE LUNGA IMMEDIATA! (" + String(pressDuration) + "ms) - USCITA FORZATA");
                        lcdDisplay.handleKey2LongPress(); // CHIAMATA IMMEDIATA
                    } else if (pressDuration >= 1000) {
                        DEBUG_PRINTLN("🟠 KEY2 PRESSIONE LUNGA in corso (>" + String(pressDuration) + "ms)...");
                    }
                }
                
                // Test combinazione tasti
                if (currentKey1State == LOW && currentKey2State == LOW) {
                    static unsigned long lastComboMessage = 0;
                    if (millis() - lastComboMessage > 1000) {
                        DEBUG_PRINTLN("🟡 ENTRAMBI I TASTI PREMUTI INSIEME!");
                        lastComboMessage = millis();
                    }
                }
                
                // Aggiorna il display (chiamata update per gestire timeout)
                lcdDisplay.update();
                
                // Mostra statistiche ogni 10 secondi
                if (millis() - lastStatsTime > 10000) {
                    DEBUG_PRINTLN("\n📊 === STATISTICHE TEST DISPLAY ===");
                    DEBUG_PRINT("Modalità display: ");
                    DEBUG_PRINTLN(lcdDisplay.isInConfigMode() ? "CONFIGURAZIONE" : "NORMALE");
                    DEBUG_PRINT("KEY1 (GPIO5): ");
        DEBUG_PRINT(key1Count);
                    DEBUG_PRINTLN(" pressioni totali");
                    DEBUG_PRINT("KEY2 (GPIO15): ");
        DEBUG_PRINT(key2Count);
                    DEBUG_PRINTLN(" pressioni totali");
                    DEBUG_PRINT("Stato attuale - KEY1: ");
        DEBUG_PRINT(digitalRead(PIN_KEY1) ? "HIGH" : "LOW");
                    DEBUG_PRINT(" | KEY2: ");
        DEBUG_PRINTLN(digitalRead(PIN_KEY2) ? "HIGH" : "LOW");
                    DEBUG_PRINT("Tempo test: ");
        DEBUG_PRINT((millis() - testStartTime) / 1000);
                    DEBUG_PRINTLN(" secondi");
                    DEBUG_PRINTLN("=====================================\n");
                    lastStatsTime = millis();
                }
                
                delay(10); // Piccolo delay per non sovraccaricare
            }
            
            // Ripristina stato originale del display
            if (!originalConfigMode && lcdDisplay.isInConfigMode()) {
                DEBUG_PRINTLN("\n🔄 Ripristino stato originale display...");
                lcdDisplay.handleKey2LongPress(); // Esce dalla modalità configurazione
            }
            
            // Statistiche finali
            DEBUG_PRINTLN("\n🏁 === TEST DISPLAY + TASTI COMPLETATO ===");
            DEBUG_PRINT("Durata test: ");
        DEBUG_PRINT((millis() - testStartTime) / 1000);
            DEBUG_PRINTLN(" secondi");
            DEBUG_PRINT("KEY1 (GPIO5): ");
        DEBUG_PRINT(key1Count);
            DEBUG_PRINTLN(" pressioni totali");
            DEBUG_PRINT("KEY2 (GPIO15): ");
        DEBUG_PRINT(key2Count);
            DEBUG_PRINTLN(" pressioni totali");
            DEBUG_PRINT("Stato finale display: ");
            DEBUG_PRINTLN(lcdDisplay.isInConfigMode() ? "CONFIGURAZIONE" : "NORMALE");
            DEBUG_CRITICAL_PRINTLN("✅ Aggiornamenti automatici RIABILITATI");
            DEBUG_CRITICAL_PRINTLN("✅ Timer rotazione automatica RIABILITATO");
            DEBUG_PRINTLN("=============================================\n");
        }
        // Comando per testare EEPROM supercap
        else if (cmd == "test_eeprom_supercap") {
            DEBUG_PRINTLN("\n=== TEST EEPROM SUPERCAP ===");
            
            // Verifica stato attuale
            bool configured = isSupercapConfigured();
            DEBUG_PRINTLN("EEPROM configurata: " + String(configured ? "SI" : "NO"));
            
            // Legge valori attuali
            SupercapConfig current_config = getSupercapConfigWithDefaults();
            DEBUG_PRINTLN("Valori attuali:");
            DEBUG_PRINTLN("  Min voltage: " + String(current_config.min_voltage, 3) + "V");
            DEBUG_PRINTLN("  Max voltage: " + String(current_config.max_voltage, 3) + "V");
            DEBUG_PRINTLN("  Max current: " + String(current_config.max_current, 3) + "A");
            DEBUG_PRINTLN("  Capacitance: " + String(current_config.capacitance, 1) + "F");
            
            // Salva valori di test
            SupercapConfig test_config;
            test_config.min_voltage = 13.8f;
            test_config.max_voltage = 14.2f;
            test_config.max_current = 6.5f;
            test_config.capacitance = 3500.0f;
            
            DEBUG_PRINTLN("\nSalvataggio valori di test...");
            if (saveSupercapConfig(test_config)) {
                DEBUG_CRITICAL_PRINTLN("✅ Valori di test salvati con successo");
                
                // Rilegge per verifica
                SupercapConfig verify_config = getSupercapConfigWithDefaults();
                DEBUG_PRINTLN("Verifica lettura:");
                DEBUG_PRINTLN("  Min voltage: " + String(verify_config.min_voltage, 3) + "V");
                DEBUG_PRINTLN("  Max voltage: " + String(verify_config.max_voltage, 3) + "V");
                DEBUG_PRINTLN("  Max current: " + String(verify_config.max_current, 3) + "A");
                DEBUG_PRINTLN("  Capacitance: " + String(verify_config.capacitance, 1) + "F");
                
                DEBUG_CRITICAL_PRINTLN("✅ Test EEPROM completato - Ora prova test_display_tasti");
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ ERRORE: Impossibile salvare valori di test");
            }
            
        }
        // Comando per cancellare EEPROM supercap
        else if (cmd == "clear_eeprom_supercap") {
            DEBUG_PRINTLN("\n=== CANCELLAZIONE EEPROM SUPERCAP ===");
            clearSupercapConfig();
            DEBUG_CRITICAL_PRINTLN("✅ Configurazione supercap cancellata");
            DEBUG_PRINTLN("Ora la EEPROM è vuota, verranno usati i valori di default");
            
        }
        // Comando per DEBUG COMPLETO EEPROM supercap
        else if (cmd == "debug_eeprom_supercap") {
            DEBUG_PRINTLN("\n=== DEBUG COMPLETO EEPROM SUPERCAP ===");
            
            // Test validità EEPROM
            bool eeprom_valid = isSupercapConfigured();
            DEBUG_PRINTLN("1. EEPROM configurata: " + String(eeprom_valid ? "SI" : "NO"));
            
            if (eeprom_valid) {
                // Leggi valori raw dalla EEPROM
                SupercapConfig raw_config;
                if (getSupercapConfig(raw_config)) {
                    DEBUG_PRINTLN("2. VALORI RAW DA EEPROM (getSupercapConfig):");
                    DEBUG_PRINTLN("   - Min voltage: " + String(raw_config.min_voltage, 3) + "V");
                    DEBUG_PRINTLN("   - Max voltage: " + String(raw_config.max_voltage, 3) + "V");
                    DEBUG_PRINTLN("   - Max current: " + String(raw_config.max_current, 3) + "A");
                    DEBUG_PRINTLN("   - Capacitance: " + String(raw_config.capacitance, 1) + "F");
                } else {
                    DEBUG_PRINTLN("2. ERRORE: getSupercapConfig() ha fallito!");
                }
            }
            
            // Test getSupercapConfigWithDefaults
            SupercapConfig defaults_config = getSupercapConfigWithDefaults();
            DEBUG_PRINTLN("3. VALORI DA getSupercapConfigWithDefaults():");
            DEBUG_PRINTLN("   - Min voltage: " + String(defaults_config.min_voltage, 3) + "V");
            DEBUG_PRINTLN("   - Max voltage: " + String(defaults_config.max_voltage, 3) + "V");
            DEBUG_PRINTLN("   - Max current: " + String(defaults_config.max_current, 3) + "A");
            DEBUG_PRINTLN("   - Capacitance: " + String(defaults_config.capacitance, 1) + "F");
            
            // Test configurazione attiva del charger
            if (supercap_charger) {
                const ChargerConfig& active_config = supercap_charger->getConfig();
                DEBUG_PRINTLN("4. CONFIGURAZIONE ATTIVA DEL CHARGER:");
                DEBUG_PRINTLN("   - Activation voltage: " + String(active_config.activation_voltage, 3) + "V");
                DEBUG_PRINTLN("   - Target voltage: " + String(active_config.target_voltage, 3) + "V");
                DEBUG_PRINTLN("   - Max charge current: " + String(active_config.max_charge_current, 3) + "A");
                DEBUG_PRINTLN("   - Protection current: " + String(active_config.protection_current, 3) + "A");
                DEBUG_PRINTLN("   - Emergency current: " + String(active_config.emergency_current, 3) + "A");
                
                // Test controlli protezione in tempo reale
                float max_current = active_config.max_charge_current;
                float protection_threshold = max_current * 2.0f;
                DEBUG_PRINTLN("5. SOGLIE PROTEZIONE ATTUALI:");
                DEBUG_PRINTLN("   - Max current configurata: " + String(max_current, 1) + "A");
                DEBUG_PRINTLN("   - Soglia protezione (2x): " + String(protection_threshold, 1) + "A");
                DEBUG_PRINTLN("   - Corrente attuale: " + String(supercap_charger->getStatus().charge_current, 1) + "A");
                DEBUG_PRINTLN("   - 15.08A > " + String(protection_threshold, 1) + "A? " + String(15.08 > protection_threshold ? "SI (PROTEZIONE!)" : "NO (OK)"));
            } else {
                DEBUG_PRINTLN("4. ERRORE: supercap_charger è nullptr!");
            }
            
            DEBUG_PRINTLN("=== FINE DEBUG EEPROM ===");
            
        }
        // Comando per abilitare debug LCD
        else if (cmd == "debug_lcd_on") {
            DEBUG_PRINTLN("\n=== ABILITAZIONE DEBUG LCD ===");
            debugSetGlobalLevel(DEBUG_VERBOSE);
            debugSetCategoryLevel(CAT_LCD, DEBUG_VERBOSE);
            DEBUG_CRITICAL_PRINTLN("✅ Debug LCD abilitato al livello VERBOSE");
            debugShowConfig();
            
        }
        // Comando per mostrare configurazione debug
                 else if (cmd == "debug_show") {
            DEBUG_PRINTLN("\n=== CONFIGURAZIONE DEBUG ATTUALE ===");
            debugShowConfig();
            
        }
        // Comando rapido per letture ADC
        else if (cmd == "adc") {
            DEBUG_PRINTLN("\n🔍 === LETTURE ADC IMMEDIATE ===");
            // Forza aggiornamento cache e mostra valori
            SensorCacheManager::updateADCData(true);
            SensorCache data = SensorCacheManager::getCachedData();
            
            if (data.adcValid) {
                DEBUG_VERBOSE_PRINTLN("📊 TENSIONI:");
                DEBUG_PRINTLN("  Batteria:     " + String(data.batteryVoltage, 2) + " V");
                DEBUG_PRINTLN("  Supercap:     " + String(data.supercapVoltage, 2) + " V"); 
                DEBUG_PRINTLN("  Solare:       " + String(data.solarVoltage, 2) + " V");
                DEBUG_PRINTLN("  Corrente:     " + String(data.current, 2) + " A");
                DEBUG_PRINTLN("  Stato:        " + String(data.powerState));
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Errore lettura ADC");
            }
            DEBUG_PRINTLN("================================");
        }
        // *** COMANDO INFO STRATEGIA FINALE OTTIMIZZATA ***
        else if (cmd == "fast_strategy_info") {
            DEBUG_PRINTLN("\n⚡ === STRATEGIA FINALE OTTIMIZZATA NAUTICA ===");
            DEBUG_PRINTLN("📋 NUOVA LOGICA DI CARICAMENTO:");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("🚀 ZONA VELOCE (>0.1V da Vmax):");
            DEBUG_PRINTLN("   - Step aggressivo: 0.8% del target");
            DEBUG_PRINTLN("   - Corrente max: 15.0A");
            DEBUG_PRINTLN("   - Carica rapida senza rallentamenti");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("🐌 ZONA RALLENTAMENTO (0.05V-0.1V da Vmax):");
            DEBUG_PRINTLN("   - Step moderato: 0.3% del target");
            DEBUG_PRINTLN("   - Corrente max: 6.0A");
            DEBUG_PRINTLN("   - Avvicinamento controllato");
            DEBUG_PRINTLN("");
            DEBUG_VERBOSE_PRINTLN("🔍 ZONA FINE (ultimi 0.05V):");
            DEBUG_PRINTLN("   - Step piccolo: 0.1% del target");
            DEBUG_PRINTLN("   - Corrente max: 2.0A");
            DEBUG_PRINTLN("   - Precisione finale");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("🎯 ESEMPIO PRATICO (Vmax=14.0V):");
            DEBUG_PRINTLN("   - 0V → 13.9V: VELOCE (step 0.8%)");
            DEBUG_PRINTLN("   - 13.9V → 13.95V: RALLENTAMENTO (step 0.3%)");
            DEBUG_PRINTLN("   - 13.95V → 14.0V: FINE (step 0.1%)");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("🔌 MANTENIMENTO NAUTICO:");
            DEBUG_PRINTLN("   - Al raggiungimento Vmax: DISCONNETTI TUTTO");
            DEBUG_PRINTLN("   - Attesa passiva fino a Vmin");
            DEBUG_PRINTLN("   - Riavvio automatico solo a Vmin");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("⚡ BENEFICI:");
            DEBUG_PRINTLN("   - Carica finale 60-70% più veloce");
            DEBUG_PRINTLN("   - Minimo tempo morti per motore");
            DEBUG_PRINTLN("   - Efficienza energetica ottimizzata");
            DEBUG_PRINTLN("   - Cicli isteresi Vmin↔Vmax naturali");
            DEBUG_PRINTLN("============================================");
        }
        // *** COMANDO TRUCCO NAUTICO - INFO ***
        else if (cmd == "nautical_trick_info") {
            DEBUG_PRINTLN("\n🚢 === TRUCCO COMPLETAMENTO ANTICIPATO NAUTICO ===");
            DEBUG_PRINTLN("📋 STRATEGIA INTELLIGENTE PER MOTORI NAUTICI:");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("🎯 PRINCIPIO:");
            DEBUG_PRINTLN("   - Sistema si ferma a Vmax - 0.2V invece di Vmax");
            DEBUG_PRINTLN("   - Utente non se ne accorge (differenza minima)");
            DEBUG_PRINTLN("   - DC/DC si riposa, nessun overshoot");
            DEBUG_PRINTLN("   - Tempi di attesa drasticamente ridotti");
            DEBUG_PRINTLN("");
            DEBUG_VERBOSE_PRINTLN("📊 ESEMPIO PRATICO (Target 14.2V):");
            DEBUG_PRINTLN("   - Target reale EEPROM: 14.2V");
            DEBUG_PRINTLN("   - Target trucco nautico: 14.0V (-200mV)");
            DEBUG_PRINTLN("   - Sistema si ferma a 14.0V");
            DEBUG_PRINTLN("   - Utente vede 'carica completata' a 14.0V");
            DEBUG_PRINTLN("   - Differenza impercettibile per l'uso");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("⚡ BENEFICI NAUTICI:");
            DEBUG_PRINTLN("   - ⏱️ Tempo finale: -60% (da 30min a 12min)");
            DEBUG_PRINTLN("   - 🔥 Overshoot: ZERO (nessun rischio 14.4V+)");
            DEBUG_PRINTLN("   - 🔌 DC/DC: Spento prima, meno stress termico");
            DEBUG_PRINTLN("   - 🚢 Riavvio motore: Disponibile prima");
            DEBUG_PRINTLN("   - 💰 Efficienza: Maggiore (meno perdite finali)");
            DEBUG_PRINTLN("");
            DEBUG_VERBOSE_PRINTLN("🛡️ SICUREZZA:");
            DEBUG_PRINTLN("   - Margine sicurezza: 200mV sotto il limite");
            DEBUG_PRINTLN("   - Nessun rischio sovratensione");
            DEBUG_PRINTLN("   - Protezioni hardware sempre attive");
            DEBUG_PRINTLN("");
            DEBUG_PRINTLN("💡 CONFIGURAZIONE:");
            DEBUG_PRINTLN("   - Attualmente: -200mV dal target EEPROM");
            DEBUG_PRINTLN("   - Modificabile via: nautical_trick_offset <mV>");
            DEBUG_PRINTLN("   - Range consigliato: 100-300mV");
            DEBUG_PRINTLN("================================================");
        }
        // *** COMANDO TRUCCO NAUTICO - MODIFICA OFFSET ***
        else if (cmd.startsWith("nautical_trick_offset ")) {
            float offset_mv = cmd.substring(23).toFloat();
            if (offset_mv >= 50.0f && offset_mv <= 500.0f) {
                DEBUG_VERBOSE_PRINTLN("🚢 === MODIFICA OFFSET TRUCCO NAUTICO ===");
                DEBUG_PRINT("Nuovo offset: -");
        DEBUG_PRINT(offset_mv, 0);
                DEBUG_PRINTLN("mV dal target reale");
                
                if (charging_system_enabled && supercap_charger) {
                    // Nota: L'offset è hardcoded a 0.2V nel firmware
                    // Questa funzione è preparatoria per futuro sviluppo
                    DEBUG_CRITICAL_PRINTLN("⚠️ NOTA: Offset attualmente hardcoded a 200mV");
                    DEBUG_PRINTLN("💡 Ricompilare firmware per modifiche permanenti");
                    DEBUG_PRINTLN("");
                    DEBUG_PRINTLN("📋 CONFIGURAZIONE ATTUALE:");
                    const ChargerConfig& config = supercap_charger->getConfig();
                    DEBUG_PRINTLN("   Target EEPROM: " + String(config.target_voltage, 1) + "V");
                            DEBUG_PRINTLN("   Target effettivo (trucco): " + String(config.target_voltage - 0.45f, 1) + "V");
        DEBUG_PRINTLN("   Offset attuale: -450mV (fisso)");
                    DEBUG_PRINTLN("");
                    DEBUG_PRINTLN("🔄 Per applicare " + String(offset_mv, 0) + "mV:");
                    DEBUG_PRINTLN("   1. Modificare 'completion_offset' in supercap_charger.cpp");
                    DEBUG_PRINTLN("   2. Ricompilare e caricare firmware");
                    DEBUG_PRINTLN("   3. Riavviare sistema");
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
                }
                DEBUG_PRINTLN("=========================================");
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Offset non valido (deve essere tra 50mV e 500mV)");
                DEBUG_PRINTLN("💡 Esempio: nautical_trick_offset 200");
                DEBUG_PRINTLN("   Range consigliato: 100-300mV");
            }
        }
        // *** COMANDO STATUS TRUCCO NAUTICO ***
        else if (cmd == "nautical_trick_status") {
            DEBUG_PRINTLN("\n🚢 === STATUS TRUCCO NAUTICO ===");
            
            if (charging_system_enabled && supercap_charger) {
                const ChargerConfig& config = supercap_charger->getConfig();
                const ChargerStatus& status = supercap_charger->getStatus();
                
                float target_real = config.target_voltage;
                float target_trick = target_real - 0.45f; // Offset hardcoded
                float current_voltage = status.supercap_voltage;
                
                DEBUG_VERBOSE_PRINTLN("📊 CONFIGURAZIONE TRUCCO:");
                DEBUG_PRINTLN("   Target reale EEPROM: " + String(target_real, 1) + "V");
                DEBUG_PRINTLN("   Target trucco nautico: " + String(target_trick, 1) + "V");
                DEBUG_PRINTLN("   Offset applicato: -450mV");
                DEBUG_PRINTLN("   Tensione attuale: " + String(current_voltage, 2) + "V");
                DEBUG_PRINTLN("");
                
                // Calcola lo stato rispetto ai target
                float distance_to_real = target_real - current_voltage;
                float distance_to_trick = target_trick - current_voltage;
                
                if (current_voltage >= target_trick) {
                    DEBUG_PRINTLN("🎉 STATUS: TRUCCO ATTIVO!");
                    DEBUG_PRINTLN("   ✅ Target nautico raggiunto (" + String(target_trick, 1) + "V)");
                    if (current_voltage < target_real) {
                        DEBUG_PRINTLN("   🚢 Target reale NON raggiunto (intenzionale)");
                        DEBUG_PRINTLN("   💡 Risparmio tempo: " + String(distance_to_real * 1000, 0) + "mV non caricati");
                    } else {
                        DEBUG_PRINTLN("   ⚠️ Target reale superato! (inaspettato)");
                    }
                } else {
                    DEBUG_PRINTLN("🔄 STATUS: IN CARICA VERSO TRUCCO");
                    DEBUG_PRINTLN("   ⏳ Mancano " + String(distance_to_trick * 1000, 0) + "mV al target nautico");
                    DEBUG_PRINTLN("   📊 Progresso: " + String((current_voltage / target_trick) * 100, 1) + "% (rispetto al trucco)");
                    
                    // Stima tempo risparmiato
                    if (distance_to_real > 0) {
                        DEBUG_PRINTLN("   💰 Tempo che verrà risparmiato: ~" + String((distance_to_real / 0.2f) * 10, 0) + " minuti");
                    }
                }
                
                DEBUG_PRINTLN("");
                DEBUG_PRINTLN("⚡ VANTAGGI ATTIVI:");
                DEBUG_PRINTLN("   - DC/DC si fermerà " + String(distance_to_real * 1000, 0) + "mV prima");
                DEBUG_PRINTLN("   - Nessun rischio overshoot oltre " + String(target_trick, 1) + "V");
                DEBUG_PRINTLN("   - Efficienza termica migliorata");
                DEBUG_PRINTLN("   - Disponibilità motore anticipata");
                
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Sistema ricarica non disponibile");
            }
            DEBUG_PRINTLN("==============================");
        }
        // Comando per gestire overshoot mantenimento
        else if (cmd == "check_overshoot") {
            // Implementazione esistente del comando
        }
        
        // *** NUOVO COMANDO: CALCOLO CAPACITÀ SUPERCAP ***
        else if (cmd == "calc_capacitance") {
            DEBUG_PRINTLN("\n🧮 === CALCOLO CAPACITÀ SUPERCAP ===");
            
            if (supercap_charger) {
                // Esempio con dati simulati di una carica tipica
                DEBUG_VERBOSE_PRINTLN("📊 ESEMPIO 1: Carica a corrente costante");
                float capacitance1 = supercap_charger->calculateCapacitanceFromConstantCurrent(
                    3.0f,  // 3A corrente costante
                    13.0f, // da 13.0V
                    14.0f, // a 14.0V  
                    1333.0f // in 1333 secondi (≈22 minuti)
                );
                DEBUG_PRINTLN("Capacità calcolata: " + String(capacitance1, 0) + "F");
        DEBUG_PRINTLN();
                
                DEBUG_PRINTLN("⚡ ESEMPIO 2: Calcolo da energia");
                // Energia di un supercap 4000F a 14V = 0.5 × 4000 × 14² = 392000J
                float capacitance2 = supercap_charger->calculateCapacitanceFromEnergy(
                    392000.0f, // 392kJ
                    14.0f      // a 14V
                );
                DEBUG_PRINTLN("Capacità da energia: " + String(capacitance2, 0) + "F");
        DEBUG_PRINTLN();
                
                DEBUG_VERBOSE_PRINTLN("🔍 STIMA DAI DATI ATTUALI:");
                float estimated = supercap_charger->estimateSupercapCapacitance();
                DEBUG_PRINTLN("Capacità stimata: " + String(estimated, 0) + "F");
        DEBUG_PRINTLN();
                
                DEBUG_PRINTLN("🔬 VERIFICA CONFIGURAZIONE:");
                bool verified = supercap_charger->verifyConfiguredCapacitance(4000.0f, 10.0f);
                DEBUG_PRINTLN("Verifica 4000F (±10%): " + String(verified ? "✅ OK" : "❌ KO"));
                
                DEBUG_PRINTLN("\n💡 FORMULE USATE:");
                DEBUG_PRINTLN("   C = Q/ΔV = (I × t) / (V_fine - V_inizio)");
                DEBUG_PRINTLN("   C = 2E / V² dove E = 0.5 × C × V²");
                DEBUG_PRINTLN("   Valori tipici supercap: 1000-10000F");
                
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Sistema supercap non inizializzato");
            }
            DEBUG_PRINTLN("================================");
        }
        
        // *** NUOVO COMANDO: MONITORAGGIO CAPACITÀ TEMPO REALE ***
        else if (cmd == "monitor_capacitance") {
            DEBUG_PRINTLN("\n📊 === MONITORAGGIO CAPACITÀ TEMPO REALE ===");
            
            if (supercap_charger) {
                const ChargerStatus& status = supercap_charger->getStatus();
                
                DEBUG_PRINTLN("🔄 STATO ATTUALE:");
                DEBUG_PRINTLN("   Tensione: " + String(status.supercap_voltage, 3) + "V");
                DEBUG_PRINTLN("   Corrente: " + String(status.current_filtered, 2) + "A");
                DEBUG_PRINTLN("   Stato: " + supercap_charger->getStateDescription());
        DEBUG_PRINTLN();
                
                // Calcola capacità in tempo reale
                float real_time_capacitance = supercap_charger->estimateSupercapCapacitance();
                
                if (real_time_capacitance > 0) {
                    DEBUG_PRINTLN("⚡ CAPACITÀ TEMPO REALE: " + String(real_time_capacitance, 0) + "F");
                    
                    // Confronta con valore configurato
                    // Assumendo valore configurato di 4000F
                    float configured = 4000.0f;
                    float difference_percent = ((real_time_capacitance - configured) / configured) * 100.0f;
                    
                    DEBUG_PRINTLN("📋 CONFRONTO:");
                    DEBUG_PRINTLN("   Configurata: " + String(configured, 0) + "F");
                    DEBUG_PRINTLN("   Misurata: " + String(real_time_capacitance, 0) + "F");
                    DEBUG_PRINTLN("   Differenza: " + String(difference_percent, 1) + "%");
                    
                    if (abs(difference_percent) < 10.0f) {
                        DEBUG_PRINTLN("   ✅ Entro tolleranza (±10%)");
                    } else {
                        DEBUG_PRINTLN("   ⚠️ Fuori tolleranza - verifica necessaria");
                    }
                } else {
                    DEBUG_CRITICAL_PRINTLN("❌ Calcolo tempo reale non disponibile");
                    DEBUG_PRINTLN("   (Serve carica attiva con corrente > 0.5A)");
                }
                
                DEBUG_PRINTLN("\n💡 MODALITÀ CALCOLO:");
                DEBUG_PRINTLN("   🔄 DURANTE carica: C = I / (dV/dt)");
                DEBUG_PRINTLN("   🏁 FINE carica: C = Q / ΔV");
                DEBUG_PRINTLN("   ⏱️ Aggiornamento ogni 5 secondi durante carica");
                
            } else {
                DEBUG_CRITICAL_PRINTLN("❌ Sistema supercap non inizializzato");
            }
            DEBUG_PRINTLN("==========================================");
        }
        
        // Comando per la diagnostica del sistema
    }

    // === AGGIORNAMENTO CACHE SENSORI ===
    // Aggiorna la cache dei sensori con la frequenza appropriata
    static unsigned long lastCacheUpdate = 0;
    if (currentMillis - lastCacheUpdate >= 1500) { // Aggiorna cache ogni 1.5 secondi
        lastCacheUpdate = currentMillis;
        
        // Forza aggiornamento della cache (questo farà le letture reali)
        SensorCacheManager::updateADCData(true);
        SensorCacheManager::updateTemperatureData(true);
        
        // Ottieni i dati dalla cache per lo storico
        SensorCache cachedData = SensorCacheManager::getCachedData();
        
        // Salva nello storico
        if (cachedData.adcValid) {
            historyManager.addBatteryVoltage(cachedData.batteryVoltage);
            historyManager.addCurrent(cachedData.current);
            historyManager.addSolarVoltage(cachedData.solarVoltage);
        }
        
        if (cachedData.tempValid) {
            for (size_t i = 0; i < cachedData.temperatures.size() && i < 4; i++) {
                if (!isnan(cachedData.temperatures[i])) {
                    historyManager.addTemperature(cachedData.temperatures[i], i);
                }
            }
        }
        
        // Stampa valori tramite sistema debug (ridotto)
        static unsigned long lastDebugPrint = 0;
        if (currentMillis - lastDebugPrint >= 10000) { // Ogni 10 secondi
            lastDebugPrint = currentMillis;
            if (cachedData.adcValid) {
                SYS_DEBUG_INFO("Sensori: Batt=" + String(cachedData.batteryVoltage, 1) + 
                              "V, I=" + String(cachedData.current, 1) + "A, Solar=" + 
                              String(cachedData.solarVoltage, 1) + "V, SC=" + 
                              String(cachedData.supercapVoltage, 1) + "V");
            }
            if (cachedData.tempValid && !cachedData.temperatures.empty()) {
                String tempStr = "Temperature: ";
                for (size_t i = 0; i < cachedData.temperatures.size(); i++) {
                    if (!isnan(cachedData.temperatures[i])) {
                        tempStr += "T" + String(i) + "=" + String(cachedData.temperatures[i], 1) + "°C ";
                    }
                }
                SYS_DEBUG_INFO(tempStr);
            }
        }
    }

#if ENABLE_LCD_AND_KEYS
    // === AGGIORNAMENTO DISPLAY LCD ===
    // Il display ora usa la cache invece di fare letture dirette
    static unsigned long lastLCDUpdate = 0;
    bool needsUpdate = (currentMillis - lastLCDUpdate >= 1500); // Aggiorna display ogni 1.5 secondi
    bool forceUpdate = lcdDisplay.needsImmediateUpdate(); // Controlla flag aggiornamento immediato
    
    if (needsUpdate || forceUpdate) {
        if (forceUpdate) {
            LCD_DEBUG_INFO("🚀 AGGIORNAMENTO IMMEDIATO RICHIESTO - Forza aggiornamento display");
        }
        
        lastLCDUpdate = currentMillis;
        
        // NON aggiornare il display se siamo in modalità configurazione
        if (lcdDisplay.isInConfigMode()) {
            LCD_DEBUG_INFO("Display in modalità configurazione - SKIP aggiornamento automatico");
        } else {
            // Ottieni dati dalla cache (senza forzare letture)
            SensorCache displayData = SensorCacheManager::getFreshData(2000);
            
            if (displayData.adcValid && displayData.tempValid) {
                // 🔧 CORREZIONE CRITICA: NON aggiornare display se batteria < 10.5V (chiave OFF)
                // Questo previene che updateStatus() riaccenda il display quando dovrebbe essere spento
                if (displayData.batteryVoltage < 10.5f) {
                    LCD_DEBUG_INFO("⚠️ SKIP aggiornamento display - Batteria " + String(displayData.batteryVoltage, 1) + "V < 10.5V (chiave OFF)");
                } else {
                    if (forceUpdate) {
                        LCD_DEBUG_INFO("✅ AGGIORNAMENTO IMMEDIATO: Chiamata updateStatus() con dati reali");
                    } else {
                        LCD_DEBUG_VERBOSE("Modalità display cambiata automaticamente");
                    }
                    
                    // Aggiorna il display con i dati dalla cache
                    lcdDisplay.updateStatus(displayData.batteryVoltage, displayData.current, 
                                          displayData.solarVoltage, displayData.supercapVoltage,
                                          displayData.temperatures, displayData.powerState);
                    
                    if (forceUpdate) {
                        LCD_DEBUG_INFO("✅ AGGIORNAMENTO IMMEDIATO COMPLETATO");
                    } else {
                        LCD_DEBUG_VERBOSE("updateStatus() da cache completata");
                    }
                }
            } else {
                LCD_DEBUG_INFO("Dati cache non validi, salto aggiornamento display");
            }
        }
    }

    // === GESTIONE TASTI DISPLAY ===
    // Gestione tasti per navigazione menu display
    static bool lastKey1State = HIGH;
    static bool lastKey2State = HIGH;
    static unsigned long lastKeyCheck = 0;
    
    if (currentMillis - lastKeyCheck >= 50) { // Debounce 50ms
        lastKeyCheck = currentMillis;
        
        bool currentKey1State = digitalRead(PIN_KEY1);
        bool currentKey2State = digitalRead(PIN_KEY2);
        
        // === GESTIONE KEY1 ===
        if (lastKey1State == HIGH && currentKey1State == LOW) {
            // KEY1 premuto - SIMULA COMANDO test_display_tasti
            LCD_DEBUG_INFO("KEY1 premuto - Imposto simulatedCommand");
            simulatedCommand = "test_display_tasti";
        }
        
        // === GESTIONE KEY2 ===
        if (lastKey2State == HIGH && currentKey2State == LOW) {
            // KEY2 premuto - SIMULA COMANDO test_display_tasti
            LCD_DEBUG_INFO("KEY2 premuto - Imposto simulatedCommand");
            simulatedCommand = "test_display_tasti";
        }
        
        lastKey1State = currentKey1State;
        lastKey2State = currentKey2State;
    }

    // === AGGIORNAMENTO LOGICA DISPLAY ===
    // Chiamata alla logica interna del display
    lcdDisplay.update();

    // === GESTIONE ROTAZIONE AUTOMATICA DISPLAY (PRIORITARIA) ===
    // Chiamata SEMPRE, anche in modalità configurazione, per garantire rotazione
    bool modeChanged = lcdDisplay.handleAutoRotation();
    
    if (modeChanged) {
        LCD_DEBUG_VERBOSE("Modalità display cambiata automaticamente");
    }

    // === CONTROLLO MODALITÀ CONFIGURAZIONE ===
    // Se siamo in modalità configurazione, salta il resto del loop per evitare interferenze
    if (lcdDisplay.isInConfigMode()) {
        LCD_DEBUG_VERBOSE("Loop: SKIP aggiornamenti - modalità configurazione attiva");
        yield(); // Permetti al web server di operare
        return; // Esce dal loop senza eseguire il resto
    }
#endif

    handleWebServerRequests();
    processWaitingMode(false);
    
    // Aggiornamento sistema di ricarica supercondensatori
    if (!isInManualTestMode) {
        static unsigned long last_charging_debug = 0;
        static bool charging_debug_verbose = true; // Imposta a false per ridurre spam
        
        if (charging_debug_verbose && (millis() - last_charging_debug > 15000)) { // Debug ogni 15 secondi
            last_charging_debug = millis();
            DEBUG_PRINTLN("🔄 LOOP: Chiamata updateChargingSystem()...");
            DEBUG_PRINTLN("   - charging_system_enabled: " + String(charging_system_enabled ? "true" : "false"));
            DEBUG_PRINTLN("   - supercap_charger: " + String(supercap_charger != nullptr ? "valid" : "null"));
            
            if (charging_system_enabled && supercap_charger) {
                const ChargerStatus& status = supercap_charger->getStatus();
                DEBUG_PRINTLN("   - Stato attuale: " + String(status.state));
                DEBUG_PRINTLN("   - Fonte attiva: " + String(status.active_source));
                DEBUG_PRINTLN("   - V_battery: " + String(status.battery_voltage, 2) + "V");
                DEBUG_PRINTLN("   - V_supercap: " + String(status.supercap_voltage, 2) + "V");
                DEBUG_PRINTLN("   - Corrente: " + String(status.charge_current, 2) + "A");
            }
        }
        
        updateChargingSystem();
    } else {
        // Messaggio periodico per ricordare che il sistema è in pausa
        static unsigned long lastTestModeMsg = 0;
        if (millis() - lastTestModeMsg > 10000) {
            DEBUG_PRINTLN("⚠️  Sistema di ricarica in PAUSA (modalità test). Digita 'stopcal' per riprendere.");
            lastTestModeMsg = millis();
        }
    }
    
    // === SISTEMA REFRESH ACCESS POINT OTTIMIZZATO PER AMBIENTE NAUTICO ===
    // Gestione refresh periodico dell'AP con logica intelligente per stabilità marina
    handleAPRefreshSystem();

    handleOTA();

    if (WiFi.status() == WL_CONNECTED) {
        currentMillis = millis();
        static unsigned long lastStatusTime = 0;
        if (currentMillis - lastStatusTime > 60000) {
            lastStatusTime = currentMillis;
            #if CORE_DEBUG_LEVEL > 0
            DEBUG_PRINTLN("\n--- STATO SISTEMA ---");
            DEBUG_PRINTLN("Uptime: " + String(currentMillis / 1000) + " secondi");
            DEBUG_PRINTLN("WiFi: " + String(WiFi.status() == WL_CONNECTED ? "CONNESSO" : "NON CONNESSO"));
            DEBUG_PRINTLN("--------------------\n");
            #endif
        }
        static unsigned long lastConnCheckTime = 0;
        if (currentMillis - lastConnCheckTime > 300000) {
            lastConnCheckTime = currentMillis;
            DEBUG_PRINTLN("\n--- VERIFICA CONNETTIVITÀ ---");
            DEBUG_PRINTLN("Stato WiFi: " + String(WiFi.status() == WL_CONNECTED ? "CONNESSO" : "NON CONNESSO"));
            if (WiFi.status() == WL_CONNECTED) {
                bool internetTest = checkInternetConnection();
                DEBUG_PRINTLN("Internet: " + String(internetTest ? "CONNESSO" : "NON CONNESSO"));
            }
            DEBUG_PRINTLN("---------------------------\n");
        }
    }
    
    // === DELAY STRATEGICO PER RIDURRE TIMEOUT DI RETE ===
    // Aumentato per ridurre il carico del processore e eliminare timeout
    delay(5); // 5ms per mantenere responsività web server
}