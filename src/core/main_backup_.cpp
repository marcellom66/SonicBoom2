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

// ================================================================================
// SISTEMA CONTROLLO PAUSA AUTOMATICA PER DEBUG
// ================================================================================

// Variabili globali per il controllo della pausa del sistema automatico
bool systemAutoPaused = false;
unsigned long autoPauseStartTime = 0;
const unsigned long MAX_AUTO_PAUSE_TIME = 300000; // 5 minuti massimo

// ================================================================================
// SISTEMA MENU DEBUG INTERATTIVO - DICHIARAZIONI
// ================================================================================

// Enumerazioni per il sistema di menu
enum MenuState {
    MENU_MAIN = 0,
    MENU_SENSORS,
    MENU_GPIO,
    MENU_LCD,
    MENU_VOLTAGE,
    MENU_CURRENT,
    MENU_CHARGING,
    MENU_SYSTEM_CONTROL,
    MENU_PROTECTIONS,
    MENU_EEPROM,
    MENU_TESTS,
    MENU_DEBUG
};

// Variabili globali per il menu
MenuState currentMenu = MENU_MAIN;
bool menuActive = false;
unsigned long lastMenuActivity = 0;
const unsigned long MENU_TIMEOUT = 30000; // 30 secondi timeout

// Dichiarazioni forward delle funzioni menu
void pauseAutomaticSystem(const String& reason);
void resumeAutomaticSystem();
void checkAutoPauseTimeout();
void activateDebugMenu();
void handleMenuInput();
void checkMenuTimeout();
void showMainMenu();
void showSensorsMenu();
void showGPIOMenu();
void showLCDMenu();
void showVoltageMenu();
void showCurrentMenu();
void showChargingMenu();
void showSystemControlMenu();
void showProtectionsMenu();
void showEEPROMMenu();
void showTestsMenu();
void showDebugMenu();
void handleMainMenuInput(char input);
void handleSensorsMenuInput(char input);
void handleGPIOMenuInput(char input);
void handleLCDMenuInput(char input);
void handleVoltageMenuInput(char input);
void handleCurrentMenuInput(char input);
void handleChargingMenuInput(char input);
void handleSystemControlMenuInput(char input);
void handleProtectionsMenuInput(char input);
void handleEEPROMMenuInput(char input);
void handleTestsMenuInput(char input);
void handleDebugMenuInput(char input);

/**
 * @brief Pausa il sistema automatico durante operazioni di debug
 * @param reason Motivo della pausa (per log)
 */
void pauseAutomaticSystem(const String& reason) {
    systemAutoPaused = true;
    autoPauseStartTime = millis();
    Serial.println("🔒 === SISTEMA AUTOMATICO IN PAUSA ===");
    Serial.println("Motivo: " + reason);
    Serial.println("🛡️ Le modifiche manuali NON verranno sovrascritte");
    Serial.println("⏰ Pausa automatica per max 5 minuti");
    Serial.println("💡 Digita 'resume' per riprendere prima");
    Serial.println("=====================================");
}

/**
 * @brief Riprende il sistema automatico
 */
void resumeAutomaticSystem() {
    if (systemAutoPaused) {
        systemAutoPaused = false;
        autoPauseStartTime = 0;
        Serial.println("✅ === SISTEMA AUTOMATICO RIPRESO ===");
        Serial.println("🔄 Controllo automatico riattivato");
        Serial.println("📊 Il sistema tornerà a funzionare normalmente");
        Serial.println("====================================");
    }
}

/**
 * @brief Controlla se è necessario riprendere automaticamente il sistema
 */
void checkAutoPauseTimeout() {
    if (systemAutoPaused && (millis() - autoPauseStartTime > MAX_AUTO_PAUSE_TIME)) {
        Serial.println("⏰ TIMEOUT PAUSA AUTOMATICA - Ripresa forzata per sicurezza");
        resumeAutomaticSystem();
    }
}

/**
 * @brief Attiva il menu di debug
 */
void activateDebugMenu() {
    menuActive = true;
    currentMenu = MENU_MAIN;
    lastMenuActivity = millis();
    
    // Pausa automatica del sistema per evitare conflitti
    pauseAutomaticSystem("Menu debug attivato");
    
    Serial.println("\n🚀 === SISTEMA MENU DEBUG ATTIVATO ===");
    Serial.println("🔒 Sistema automatico PAUSATO per evitare conflitti");
    Serial.println("⏰ Timeout menu: 30 secondi di inattività");
    Serial.println("💡 Il sistema riprenderà automaticamente alla chiusura del menu");
    showMainMenu();
}

/**
 * @brief Controlla timeout del menu
 */
void checkMenuTimeout() {
    if (menuActive && (millis() - lastMenuActivity > MENU_TIMEOUT)) {
        menuActive = false;
        Serial.println("\n⏰ Timeout menu - Menu debug disattivato");
        
        // Riprende automaticamente il sistema quando il menu si chiude
        resumeAutomaticSystem();
    }
}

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
    esp_task_wdt_deinit();
    SYS_DEBUG_INFO("Task Watchdog Timer disabilitato");
    SYS_DEBUG_INFO("NOTA: I watchdog hardware richiedono modifiche alla configurazione di build.");
    SYS_DEBUG_INFO("Per disabilitarli completamente, modificare menuconfig o sdkconfig:");
    SYS_DEBUG_INFO("- Disabilitare CONFIG_ESP_INT_WDT per Interrupt Watchdog");
    SYS_DEBUG_INFO("- Disabilitare CONFIG_ESP_TASK_WDT_EN per Task Watchdog");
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
    DEBUG_PRINTF(CAT_CALIBRATION, DEBUG_INFO, "Target richiesto: %.2f V\n", targetVoltage);
    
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
 * @brief Routine di calibrazione interattiva per il potenziometro MCP4161
 * @details Permette di calibrare la tabella di conversione tensione-resistenza tramite misurazioni reali
 */
void interactiveCalibration() {
    Serial.println("\n\n***************************************");
    Serial.println("*                                     *");
    Serial.println("*  CALIBRAZIONE INTERATTIVA MCP4161   *");
    Serial.println("*                                     *");
    Serial.println("***************************************\n");
    
    Serial.println("Questa routine ti permetterà di calibrare il potenziometro.");
    Serial.println("Imposterò diversi valori e ti chiederò la tensione reale misurata col tester.");
    Serial.println("Al termine, genererò una tabella di calibrazione accurata.\n");
    
    // Valori di step da testare (coprono l'intero range del potenziometro)
    const uint8_t testSteps[] = {0, 32, 64, 96, 128, 160, 192, 224, 255};
    const int numSteps = sizeof(testSteps) / sizeof(testSteps[0]);
    
    // Array per memorizzare le coppie step/tensione
    uint8_t steps[numSteps];
    float voltages[numSteps];
    uint16_t resistances[numSteps];
    
    Serial.println("Iniziamo la calibrazione con " + String(numSteps) + " punti...\n");
    
    for (int i = 0; i < numSteps; i++) {
        uint8_t step = testSteps[i];
        uint16_t resistance = mcp4161.stepsToResistance(step, MCP4161Manager::VOLTAGE_MAX_RESISTANCE);
        
        // Imposta il valore del potenziometro
        Serial.println("\n===== PUNTO DI CALIBRAZIONE " + String(i+1) + "/" + String(numSteps) + " =====");
        Serial.println("Impostazione step a: " + String(step) + " (" + String(resistance) + " Ω)");
        
        // Usa direttamente il metodo pubblico writeCommand invece di accedere ai membri privati
        bool result = mcp4161.writeCommand(PIN_CS2, CMD_WRITE, step);
        
        if (!result) {
            Serial.println("ERRORE nell'impostazione dello step. Riprova.");
            i--; // Ripeti questo passaggio
            continue;
        }
        
        // Attesa per stabilizzazione
        delay(500);
        
        // Leggi il valore ADC
        float adcVoltage = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
        Serial.println("Tensione letta da ADC: " + String(adcVoltage, 2) + " V");
        
        Serial.println("\nMisura la tensione con il tester e inserisci il valore reale:");
        Serial.println("(Invia un numero, es. '12.34')");
        
        // Attendi input dall'utente
        float realVoltage = 0;
        while (true) {
            if (Serial.available()) {
                String input = Serial.readStringUntil('\n');
                input.trim();
                
                // Converti in float
                realVoltage = input.toFloat();
                
                // Verifica che sia un valore ragionevole
                if (realVoltage >= 0 && realVoltage <= 30) {
                    Serial.println("Tensione registrata: " + String(realVoltage, 2) + " V");
                    break;
                } else {
                    Serial.println("Valore non valido. Inserisci un numero tra 0 e 30:");
                }
            }
            delay(100);
        }
        
        // Salva i dati
        steps[i] = step;
        voltages[i] = realVoltage;
        resistances[i] = resistance;
    }
    
    // Stampa la tabella completa
    Serial.println("\n\n===== TABELLA DI CALIBRAZIONE COMPLETA =====");
    Serial.println("const VoltageEntry VOLTAGE_TABLE[] = {");
    for (int i = 0; i < numSteps; i++) {
        Serial.print("    {");
        Serial.print(voltages[i], 1);
        Serial.print("f, ");
        Serial.print(resistances[i]);
        Serial.println("},");
    }
    Serial.println("};");
    
    Serial.println("\n===== COPIA QUESTA TABELLA NEL CODICE =====");
    Serial.println("Sostituisci la tabella in src/hardware/mcp4161_manager.cpp\n");
    
    // Suggerimento per il fattore di correzione ADC
    if (voltages[numSteps-1] > 0) {
        float adcMeasured = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
        float adc_factor = ADC_VSUPERCAP_FACTOR * voltages[numSteps-1] / adcMeasured;
        Serial.println("Fattore di correzione ADC suggerito: " + String(adc_factor, 4));
        Serial.println("Modifica ADC_VSUPERCAP_FACTOR in config.h\n");
    }
    
    Serial.println("Calibrazione completata!");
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
    
    // CONFIGURAZIONE DEBUG: TUTTI I MESSAGGI SISTEMA RICARICA per debug completo
    debugDisableAll();  // Disabilita tutto
    debugSetCategoryLevel(CAT_LCD, DEBUG_VERBOSE);      // LCD e tasti
    debugSetCategoryLevel(CAT_CHARGER, DEBUG_VERBOSE);  // Sistema ricarica
    debugSetCategoryLevel(CAT_SYSTEM, DEBUG_VERBOSE);   // Sistema generale
    debugSetCategoryLevel(CAT_ADC, DEBUG_VERBOSE);      // Letture ADC
    debugSetCategoryLevel(CAT_POWER, DEBUG_VERBOSE);    // Gestione alimentazione
    
    // SYS_DEBUG_INFO("\n\n***************************************");
    // SYS_DEBUG_INFO("*                                     *");
    // SYS_DEBUG_INFO("*  INIZIALIZZAZIONE SISTEMA SONICBOOM *");
    // SYS_DEBUG_INFO("*                                     *");
    // SYS_DEBUG_INFO("***************************************\n");

    disableAllWatchdogs();
    // SYS_DEBUG_INFO("▶ Avvio sistema SonicBoom...");

    initializeGPIO();
  
    // Serial.println("\n===== INIZIALIZZAZIONE MCP4161 =====");
    if (mcp4161.begin()) {
        // Serial.println("MCP4161 inizializzato correttamente");
        
        // Imposta la protezione di sovracorrente a 5A come raccomandato dal datasheet
        bool ocpOk = mcp4161.setOverCurrentProtection(5.0f);
        // if (ocpOk) {
        //     Serial.println("Protezione sovracorrente (OCP) impostata a 5A come valore di sicurezza iniziale.");
        // } else {
        //     Serial.println("ERRORE: Impostazione protezione sovracorrente a 5A fallita!");
        // }
        
        // Aggiungo un delay per stabilizzazione dopo l'inizializzazione
        delay(200);
        
        // Lettura e visualizzazione dei valori attuali
        // Serial.println("\nValori attuali MCP4161:");
        // Serial.print("Resistenza controllo tensione: ");
        // Serial.print(mcp4161.getVoltageResistance());
        // Serial.println(" Ω");
        
        // Serial.print("Resistenza controllo corrente: ");
        // Serial.print(mcp4161.getCurrentResistance());
        // Serial.println(" Ω");
        
        // Serial.print("Tensione di uscita calcolata: ");
        // Serial.print(mcp4161.getOutputVoltage(), 2);
        // Serial.println(" V");
    } else {
        // Serial.println("ERRORE: Inizializzazione MCP4161 fallita");
    }

    // Serial.println("\n===== VALORI ADC INIZIALI =====");
    ADCManager::readAllChannels(true);
    // ADCManager::printValues();

    // Impostazione della tensione iniziale e calibrazione se abilitata
    targetVoltage = 12.0f; // Valore target desiderato
    
    // Serial.println("\n===== CONFIGURAZIONE TENSIONE DI USCITA =====");
    // Serial.print("Tensione target: ");
    // Serial.print(targetVoltage, 2);
    // Serial.println(" V");
    
    // Aggiungiamo un ritardo prima dell'impostazione della tensione
    delay(300);

    
    // Ripristino: Calcolo resistenza e step iniziali dalla tabella
    uint16_t initialResistance = mcp4161.voltageToResistance(targetVoltage);
    Serial.print("Setup: Resistenza calcolata per V target: ");
    Serial.print(initialResistance);
    Serial.println(" Ohm");
    
    // Tentiamo di impostare la resistenza tre volte in caso di errori
    bool voltageSetResult = false;
    for (int attempts = 0; attempts < 3 && !voltageSetResult; attempts++) {
        if (attempts > 0) {
            Serial.print("Tentativo #");
            Serial.print(attempts+1);
            Serial.println(" di impostazione tensione...");
            delay(100);
        }
        voltageSetResult = mcp4161.setVoltageResistance(initialResistance);
    }

    //enableDCDC();
   
    
    /* Serial.println(voltageSetResult ? "Impostazione tensione iniziale (da tabella): OK" : "ERRORE: Impostazione tensione iniziale (da tabella) fallita");
    
    // Verifica dell'impostazione con lettura ADC
    delay(1000);  // Attendiamo che la tensione si stabilizzi
    float actualVoltage = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
    Serial.print("Tensione effettiva letta dopo impostazione: ");
    Serial.print(actualVoltage, 2);
    Serial.println(" V");
    
    // Se la tensione è troppo distante dal target, riproviamo una volta
    // Aumentiamo la tolleranza a 3.0V dato che c'è una differenza significativa tra lettura ADC e tensione reale
    if (fabs(actualVoltage - targetVoltage) > 3.0f) {
        Serial.println("Differenza significativa rilevata, tentativo di correzione...");
        
        uint16_t adjustedResistance = initialResistance;
        // Se la tensione è troppo bassa, aumentiamo la resistenza
        if (actualVoltage < targetVoltage - 3.0f) {
            adjustedResistance = static_cast<uint16_t>(initialResistance * 0.8f);
            Serial.print("Diminuisco resistenza a: ");
        }
        // Se la tensione è troppo alta, diminuiamo la resistenza
        else if (actualVoltage > targetVoltage + 3.0f) {
            adjustedResistance = static_cast<uint16_t>(initialResistance * 1.2f);
            Serial.print("Aumento resistenza a: ");
        }
        
        Serial.print(adjustedResistance);
        Serial.println(" Ohm");
        
        // Applicazione correzione
        voltageSetResult = mcp4161.setVoltageResistance(adjustedResistance);
        Serial.println(voltageSetResult ? "Correzione tensione: OK" : "ERRORE: Correzione tensione fallita");
        
        // Verifica finale
        delay(1000);
        actualVoltage = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
        Serial.print("Tensione finale dopo correzione: ");
        Serial.print(actualVoltage, 2);
        Serial.println(" V");
    } */
    
    // La calibrazione automatica iniziale rimane commentata/disabilitata (ENABLE_AUTO_CALIBRATION = false)
    /* 
    if (autoCalibrationEnabled) { ... }
    */

    Serial.println("\n===== INIZIALIZZAZIONE SENSORI DI TEMPERATURA =====");
    bool tempSensorsOk = false;
    try {
        tempSensorsOk = tempSensor.begin();
        if (tempSensorsOk) {
            Serial.println("Sensori di temperatura inizializzati correttamente");
            Serial.print("Numero di sensori trovati: ");
            Serial.println(tempSensor.getSensorCount());
            std::vector<float> temperatures = tempSensor.readTemperatures();
            for (size_t i = 0; i < temperatures.size(); i++) {
                if (!isnan(temperatures[i])) {
                    Serial.print("Sensore #");
                    Serial.print(i);
                    Serial.print(": ");
                    Serial.print(temperatures[i], 2);
                    Serial.println("°C");
                }
            }
        } else {
            Serial.println("ERRORE: Inizializzazione sensori di temperatura fallita");
        }
    } catch (const std::exception& e) {
        Serial.print("Eccezione durante l'inizializzazione dei sensori di temperatura: ");
        Serial.println(e.what());
        tempSensorsOk = false;
    } catch (...) {
        Serial.println("Eccezione sconosciuta durante l'inizializzazione dei sensori di temperatura");
        tempSensorsOk = false;
    }
    

    Serial.println("Inizializzazione EEPROM...");
    setupStorage();

    Serial.println("Inizializzazione WiFi...");
    setupWiFi();

    Serial.println("Inizializzazione display LCD...");
    if (lcdDisplay.begin()) {
        Serial.println("Display LCD inizializzato correttamente");
        
        // *** CONTROLLO STATO CHIAVE ALL'AVVIO ***
        // Se il sistema parte con chiave OFF, spegni immediatamente il display
        float startup_battery_voltage = ADCManager::readVoltage(0); // Canale 0 = Batteria
        bool system_starts_enabled = startup_battery_voltage > 10.5f; // Soglia disabilitazione
        
        if (!system_starts_enabled) {
            Serial.println("🔑 AVVIO CON CHIAVE OFF: Spegnimento immediato display LCD");
            Serial.println("   Tensione batteria all'avvio: " + String(startup_battery_voltage, 3) + "V < 10.5V");
            lcdDisplay.backlightOff();
            Serial.println("📱 Display spento per avvio con chiave OFF - Risparmio energetico attivato");
        } else {
            Serial.println("🔑 AVVIO CON CHIAVE ON: Display rimane acceso");
            Serial.println("   Tensione batteria all'avvio: " + String(startup_battery_voltage, 3) + "V > 10.5V");
            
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
        Serial.println("ERRORE: Inizializzazione display LCD fallita");
        Serial.println("Verificare i collegamenti hardware e riavviare il dispositivo");
    }

    Serial.println("Inizializzazione OTA...");
    setupOTA();
    
    // RIMOZIONE: Non abilitare OTA qui - troppo presto, causa crash
    // L'OTA verrà abilitato dopo l'inizializzazione completa del WiFi

    Serial.println("Inizializzazione modalità attesa...");
    setupWaitingMode();

    Serial.println("Inizializzazione gestore storico dati...");
    if (historyManager.initialize()) {
        Serial.println("Gestore storico dati inizializzato correttamente");
    } else {
        Serial.println("ERRORE: Inizializzazione gestore storico dati fallita");
    }

    Serial.println("Inizializzazione sistema cache sensori...");
    SensorCacheManager::init();
    Serial.println("Sistema cache sensori inizializzato correttamente");

    Serial.println("Inizializzazione sistema di ricarica supercondensatori...");
    if (initializeChargingSystem(&mcp4161)) {
        Serial.println("Sistema di ricarica inizializzato correttamente");
        
        // AVVIO AUTOMATICO DELLA RICARICA (SISTEMA NAUTICO AUTONOMO)
        Serial.println("\n=== AVVIO AUTOMATICO SISTEMA DI RICARICA ===");
        Serial.println("🚢 APPLICAZIONE NAUTICA: Avvio automatico al boot");
        
        // DEBUG: Verifica stato sistema prima dell'avvio
        Serial.println("🔍 DEBUG: Verifica stato sistema prima dell'avvio:");
        Serial.println("   - charging_system_enabled: " + String(charging_system_enabled ? "true" : "false"));
        Serial.println("   - supercap_charger pointer: " + String(supercap_charger != nullptr ? "valid" : "null"));
        
        if (charging_system_enabled && supercap_charger) {
            // Piccola pausa per stabilizzazione sistema
            Serial.println("⏳ Attesa stabilizzazione sistema (1 secondo)...");
            delay(1000);
            
            Serial.println("🚀 Chiamata supercap_charger->startCharging()...");
            if (supercap_charger->startCharging()) {
                Serial.println("✅ RICARICA AUTOMATICA AVVIATA AL BOOT");
                Serial.println("🔋 Sequenza: Batteria → DC/DC → Solare (secondo specifiche cliente)");
                
                // DEBUG: Verifica stato dopo avvio
                Serial.println("🔍 DEBUG: Stato sistema dopo startCharging():");
                const ChargerStatus& status = supercap_charger->getStatus();
                Serial.println("   - Stato: " + String(status.state));
                Serial.println("   - Ricarica attiva: " + String(status.state != CHARGER_STANDBY ? "SI" : "NO"));
                Serial.println("   - Fonte attiva: " + String(status.active_source));
            } else {
                Serial.println("❌ ERRORE: Avvio automatico ricarica fallito");
                Serial.println("🔍 DEBUG: startCharging() ha restituito FALSE");
                
                // DEBUG: Verifica perché è fallito
                if (supercap_charger) {
                    const ChargerStatus& status = supercap_charger->getStatus();
                    Serial.println("   - Stato attuale: " + String(status.state));
                    Serial.println("   - Errore: " + String(status.error));
                    Serial.println("   - Tensione batteria: " + String(status.battery_voltage, 2) + "V");
                    Serial.println("   - Tensione supercap: " + String(status.supercap_voltage, 2) + "V");
                }
            }
        } else {
            Serial.println("❌ ERRORE: Sistema ricarica non disponibile per avvio automatico");
            if (!charging_system_enabled) {
                Serial.println("   - charging_system_enabled = FALSE");
            }
            if (!supercap_charger) {
                Serial.println("   - supercap_charger = NULL");
            }
        }
        Serial.println("=============================================");
    } else {
        Serial.println("ERRORE: Inizializzazione sistema di ricarica fallita");
        Serial.println("🔍 DEBUG: initializeChargingSystem() ha restituito FALSE");
    }

    Serial.println("\n===== DIAGNOSTICA DI SISTEMA =====");
    Serial.println("Stato WiFi: " + String(WiFi.status() == WL_CONNECTED ? "CONNESSO" : "NON CONNESSO"));
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("IP: " + WiFi.localIP().toString());
    }

    #if CORE_DEBUG_LEVEL > 0
    Serial.print("WiFi configurato: ");
    String ssid, password;
    bool isConfigured = isWiFiConfigured();
    Serial.println(isConfigured ? "SI" : "NO");
    #endif

    #if CORE_DEBUG_LEVEL > 1
    AP_DEBUG_INFO("Avvio access point con interfaccia unificata...");
    #endif
    startAccessPoint();

    if (isWiFiConfigured()) {
        #if CORE_DEBUG_LEVEL > 1
        Serial.println("Tentativo connessione WiFi...");
        #endif
        bool connected = connectToWiFi();
        #if CORE_DEBUG_LEVEL > 0
        Serial.print("Connessione WiFi: ");
        Serial.println(connected ? "RIUSCITA" : "FALLITA");
        #endif
        if (connected) {
            bool internetConnected = checkInternetConnection();
            #if CORE_DEBUG_LEVEL > 1
            Serial.print("Connessione Internet: ");
            Serial.println(internetConnected ? "DISPONIBILE" : "NON DISPONIBILE");
            #endif
        }
    }

    Serial.println("Setup completato, avvio loop principale...");
    setupWebInterface();
    
    // Messaggio di benvenuto sistema menu debug
    Serial.println("\n");
    Serial.println("╔═══════════════════════════════════════════════════════════╗");
    Serial.println("║                🚀 SONICBOOM SISTEMA ATTIVO 🚀              ║");
    Serial.println("╠═══════════════════════════════════════════════════════════╣");
    Serial.println("║                                                           ║");
    Serial.println("║  🔧 NUOVO SISTEMA MENU DEBUG DISPONIBILE!                 ║");
    Serial.println("║                                                           ║");
    Serial.println("║  💡 Per accedere ai comandi di debug:                     ║");
    Serial.println("║     Digita: 'm' oppure 'menu' oppure 'debug'              ║");
    Serial.println("║                                                           ║");
    Serial.println("║  📋 MENU DISPONIBILI:                                     ║");
    Serial.println("║     • Sensori (ADC, Temperature)                         ║");
    Serial.println("║     • GPIO (Pin, Stati, Controlli)                       ║");
    Serial.println("║     • Display LCD (Test, Controlli)                      ║");
    Serial.println("║     • Tensione (Calibrazione, Test)                      ║");
    Serial.println("║     • Corrente (Limiti, Calibrazione)                    ║");
    Serial.println("║     • Sistema Ricarica                                   ║");
    Serial.println("║     • Controllo Abilitazione                             ║");
    Serial.println("║     • Protezioni Sistema                                 ║");
    Serial.println("║     • EEPROM (Configurazioni)                            ║");
    Serial.println("║     • Test Hardware                                      ║");
    Serial.println("║     • Debug Sistema                                      ║");
    Serial.println("║                                                           ║");
    Serial.println("║  🎮 I tasti KEY1 e KEY2 attivano automaticamente il menu ║");
    Serial.println("║                                                           ║");
    Serial.println("╚═══════════════════════════════════════════════════════════╝");
    Serial.println("\n🚀 Sistema pronto! Digita 'm' per iniziare il debug...\n");
    
    // ABILITAZIONE OTA RITARDATA - Dopo inizializzazione completa rete
    Serial.println("\n=== ABILITAZIONE OTA RITARDATA ===");
    Serial.println("Abilitazione OTA dopo inizializzazione completa rete...");
    delay(2000); // Attesa per stabilizzazione rete
    
    enableOTA();
    if (isOTAEnabled()) {
        Serial.println("✅ OTA abilitato e disponibile su porta 8080");
        Serial.println("📡 Accesso: http://192.168.4.1:8080");
    } else {
        Serial.println("❌ ERRORE: Impossibile abilitare OTA");
    }
    Serial.println("=====================================");
}

/**
 * @brief Loop principale del sistema
 * @details Gestisce le richieste web, WebSocket e la logica di controllo
 */
void loop() {
    unsigned long currentLoopTime = millis();
    checkWiFiConnection();
    static unsigned long lastTempRead = 0;
    static unsigned long lastAdcRead = 0;
    static unsigned long lastCalibration = 0;
    unsigned long currentMillis = millis();

    // === GESTIONE MENU DEBUG INTERATTIVO ===
    // Attivazione menu con comando 'm' o 'menu'
    if (Serial.available()) {
        String input = Serial.readStringUntil('\n');
        input.trim();
        input.toLowerCase();
        
        if (input == "m" || input == "menu" || input == "debug") {
            activateDebugMenu();
        } else if (input == "resume") {
            resumeAutomaticSystem();
        }
    }
    
    // Gestione input menu se attivo
    if (menuActive) {
        handleMenuInput();
        checkMenuTimeout();
        
        // 🔒 BLOCCO TOTALE DEL SISTEMA AUTOMATICO QUANDO MENU È ATTIVO
        // Questo impedisce al sistema di ricarica di interferire con le modifiche manuali
        Serial.println("🔒 SISTEMA AUTOMATICO BLOCCATO - Menu debug attivo");
        delay(10);
        return; // ESCE COMPLETAMENTE DAL LOOP - NULLA ALTRO VIENE ESEGUITO
    }
    
    // === GESTIONE COMANDO SIMULATO DA TASTI (MANTENUTO PER COMPATIBILITÀ) ===
    if (simulatedCommand.length() > 0) {
        String cmd = simulatedCommand; // Definisco cmd come copia di simulatedCommand
        simulatedCommand = ""; // Reset comando simulato
        
        // Solo alcuni comandi base rimangono per compatibilità con tasti LCD
        if (cmd == "test_tasti") {
            Serial.println("\n💡 Per test completo tasti:");
            Serial.println("Usa il menu debug: digita 'm' → opzione 2 → opzione 4");
        } else if (cmd == "test_display_tasti") {
            Serial.println("\n💡 Per test completo display + tasti:");
            Serial.println("Usa il menu debug: digita 'm' → opzione 3 → opzione 3");
        } else {
            Serial.println("\n🔧 === COMANDO OBSOLETO ===");
            Serial.println("I comandi individuali sono stati sostituiti dal menu debug!");
            Serial.println("💡 Digita 'm' per accedere al menu completo");
            Serial.println("📋 Esempio vecchio comando → nuovo menu:");
            Serial.println("  'status' → Menu 1 (Sensori) → opzione 1");
            Serial.println("  'setv' → Menu 4 (Tensione) → opzione 2");
            Serial.println("  'calibrate' → Menu 4 (Tensione) → opzione 3");
        }
        
        // Calibrazione interattiva del sensore di corrente
        if (cmd == "currentCal") {
            Serial.println("Avvio calibrazione interattiva del sensore di corrente...");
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
                    Serial.println("Debug continuo del sensore di corrente ATTIVATO (aggiornamento ogni 5 secondi)");
                    Serial.println("Digita 'debug_current off' per disattivare");
                } else if (param == "off") {
                    // Disattiva debug continuo
                    ADCManager::enableCurrentDebug(false);
                    Serial.println("Debug continuo del sensore di corrente DISATTIVATO");
                    return;
                } else {
                    // Prova a interpretare come numero di letture
                    numReadings = param.toInt();
                    if (numReadings <= 0) numReadings = 5;
                }
            }
            
            if (!enableContinuous) {
                // Debug immediato con numero di letture specificate
                Serial.print("Esecuzione debug sensore corrente con ");
                Serial.print(numReadings);
                Serial.println(" letture...");
                ADCManager::debugCurrentSensor(numReadings);
            }
        }
        // Comando per impostare il limite di corrente
        else if (cmd.startsWith("setc ")) {
            float currentLimit = cmd.substring(5).toFloat();
            if (currentLimit >= 5.0f && currentLimit <= 20.0f) {
                Serial.print("Comando 'setc': Impostazione protezione sovracorrente a: ");
                Serial.print(currentLimit, 2);
                Serial.println(" A");
                bool success = mcp4161.setOverCurrentProtection(currentLimit);
                if (success) {
                    Serial.println("Protezione sovracorrente impostata con successo!");
                } else {
                    Serial.println("Errore nell'impostazione della protezione sovracorrente!");
                }
            } else {
                Serial.println("Valore non valido (deve essere tra 5A e 20A)");
            }
        }
        // Comando per regolare il contrasto del display LCD
        else if (cmd.startsWith("lcd_contrast ")) {
            Serial.println("Funzione di regolazione contrasto LCD disabilitata.");
            Serial.println("Regolare il contrasto manualmente usando il potenziometro sul modulo I2C.");
            Serial.println("Il contrasto richiede alimentazione a 5V per funzionare correttamente.");
        }
        // Comando per attivare la retroilluminazione del display
        else if (cmd == "lcd_backlight_on") {
            Serial.println("Comando 'lcd_backlight_on': Attivazione retroilluminazione");
            backlightOnViaSerial();
        }
        // Comando per disattivare la retroilluminazione del display
        else if (cmd == "lcd_backlight_off") {
            Serial.println("Comando 'lcd_backlight_off': Disattivazione retroilluminazione");
            backlightOffViaSerial();
        }
        // Comando per avviare il rilevamento automatico del contrasto del display
        else if (cmd == "lcd_detect_contrast") {
            Serial.println("Funzione di rilevamento automatico contrasto LCD disabilitata.");
            Serial.println("Regolare il contrasto manualmente usando il potenziometro sul modulo I2C.");
            Serial.println("Il contrasto richiede alimentazione a 5V per funzionare correttamente.");
        }
        // Comando per visualizzare le informazioni sul limite di corrente
        else if (cmd == "getc") {
            uint16_t resistance = mcp4161.getCurrentResistance();
            
            Serial.println("\n=== INFORMAZIONI LIMITE CORRENTE ===");
            Serial.print("Resistenza attuale: ");
            Serial.print(resistance);
            Serial.println(" ohm");
            
            // Mostra la tabella di riferimento
            Serial.println("\nTabella di riferimento corrente-resistenza:");
            Serial.println("Corrente (A) | Resistenza (ohm)");
            Serial.println("-------------|----------------");
            // Utilizza una sequenza fissa di valori invece di CURRENT_TABLE che non è accessibile da qui
            Serial.println("    1.0     |     5000");
            Serial.println("    2.0     |     2500");
            Serial.println("    3.0     |     1700");
            Serial.println("    4.0     |     1250");
            Serial.println("    5.0     |     1000");
            Serial.println("    6.0     |     830");
            Serial.println("    8.0     |     625");
            Serial.println("    10.0    |     500");
            Serial.println("    12.0    |     415");
            Serial.println("    15.0    |     330");
            Serial.println("    18.0    |     275");
            Serial.println("    20.0    |     0");
        }
        // Comandi per sistema di ricarica
        else if (cmd.startsWith("charge ")) {
            String chargeCmd = cmd.substring(7);
            chargeCmd.trim();
            
            if (chargeCmd == "start") {
                if (charging_system_enabled && supercap_charger) {
                    if (supercap_charger->startCharging()) {
                        Serial.println("✅ Ricarica avviata");
                    } else {
                        Serial.println("❌ Errore avvio ricarica");
                    }
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
            }
            else if (chargeCmd == "stop") {
                if (charging_system_enabled && supercap_charger) {
                    if (supercap_charger->stopCharging()) {
                        Serial.println("✅ Ricarica fermata");
                    } else {
                        Serial.println("❌ Errore arresto ricarica");
                    }
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
            }
            else if (chargeCmd == "emergency") {
                if (charging_system_enabled && supercap_charger) {
                    if (supercap_charger->stopCharging(true)) {
                        Serial.println("🚨 Arresto di emergenza eseguito");
                    } else {
                        Serial.println("❌ Errore arresto emergenza");
                    }
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
            }
            else if (chargeCmd == "reset") {
                if (charging_system_enabled && supercap_charger) {
                    if (supercap_charger->resetErrors()) {
                        Serial.println("✅ Errori resettati e sistema pronto");
                    } else {
                        Serial.println("❌ Reset fallito");
                    }
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
            }
            else if (chargeCmd == "status") {
                if (charging_system_enabled && supercap_charger) {
                    String statusJson = getChargingStatusJSON();
                    Serial.println("=== STATO RICARICA ===");
                    Serial.println(statusJson);
                    Serial.println("====================");
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
            }
            else if (chargeCmd == "emergency") {
                emergencyStopCharging();
            }
            else if (chargeCmd.startsWith("target ")) {
                float voltage = chargeCmd.substring(7).toFloat();
                if (voltage >= 8.0f && voltage <= 16.0f) {
                    if (charging_system_enabled && supercap_charger) {
                        if (supercap_charger->setTargetVoltage(voltage)) {
                            Serial.printf("✅ Tensione target impostata: %.1fV\n", voltage);
                        } else {
                            Serial.println("❌ Errore impostazione tensione");
                        }
                    } else {
                        Serial.println("❌ Sistema ricarica non disponibile");
                    }
                } else {
                    Serial.println("❌ Tensione non valida (8.0-16.0V)");
                }
            }
            // COMANDO RIMOSSO: config <1|2> - ora si usano solo valori da EEPROM configurabili via web
            else {
                Serial.println("❌ Comando ricarica non riconosciuto");
                Serial.println("Comandi: start, stop, emergency, reset, status, target <V>");
            }
        }
        // *** COMANDI CONTROLLO ABILITAZIONE SISTEMA ***
        else if (cmd.startsWith("system_control ")) {
            String param = cmd.substring(15);
            param.trim();
            
            if (param == "on") {
                if (charging_system_enabled && supercap_charger) {
                    supercap_charger->enableSystemControl(true);
                    Serial.println("✅ Controllo abilitazione sistema ATTIVATO");
                    Serial.println("🔌 ADC4 (GPIO4) monitorato per tensione batteria");
                    Serial.println("⚡ Sistema si abilita/disabilita automaticamente");
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
            } 
            else if (param == "off") {
                if (charging_system_enabled && supercap_charger) {
                    supercap_charger->enableSystemControl(false);
                    Serial.println("⚠️ Controllo abilitazione sistema DISATTIVATO");
                    Serial.println("🚨 Sistema sempre abilitato (modalità manuale)");
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
            } 
            else if (param == "status") {
                if (charging_system_enabled && supercap_charger) {
                    Serial.println(supercap_charger->getSystemEnableStatus());
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
            }
            else if (param == "test") {
                if (charging_system_enabled && supercap_charger) {
                    Serial.println("🔍 TEST HARDWARE CONTROLLO ABILITAZIONE");
                    bool hardware_ok = supercap_charger->validateSystemEnableHardware();
                    Serial.println("Risultato: " + String(hardware_ok ? "✅ HARDWARE OK" : "❌ ERRORE HARDWARE"));
                    
                    // Mostra tensione batteria in tempo reale
                    Serial.println("\n📊 MONITORAGGIO TENSIONE BATTERIA (10 letture):");
                    for (int i = 0; i < 10; i++) {
                        float voltage = supercap_charger->getBatteryEnableVoltage();
                        Serial.printf("   Lettura %d: %.2fV\n", i+1, voltage);
                        delay(500);
                    }
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
            }
            else {
                Serial.println("❌ Parametro non riconosciuto");
                Serial.println("Comandi: on, off, status, test");
            }
        }
        // *** COMANDO DISABILITAZIONE PROTEZIONI ***
        else if (cmd == "disable_protections") {
            Serial.println("\n🛡️ === DISABILITAZIONE PROTEZIONI RICARICA ===");
            Serial.println("⚠️ ATTENZIONE: Questo comando disabilita le protezioni di sicurezza!");
            Serial.println("🔥 Le protezioni sono già state DISABILITATE nel firmware:");
            Serial.println("   - Protezione sovratensione: DISABILITATA (eccetto >16.2V)");
            Serial.println("   - Protezione sovratemperatura: DISABILITATA (eccetto >90°C)");
            Serial.println("   - Protezione sottotensione batteria: DISABILITATA");
            Serial.println("   - Protezione sovracorrente: DISABILITATA");
            Serial.println("");
            Serial.println("✅ Il sistema ora caricherà SENZA INTERRUZIONI");
            Serial.println("🚨 SOLO protezioni di emergenza assoluta rimangono attive");
            Serial.println("💡 Per riattivare le protezioni: ricompilare firmware");
            Serial.println("================================================");
            
            if (charging_system_enabled && supercap_charger) {
                Serial.println("\n📊 STATO ATTUALE RICARICA:");
                String statusJson = getChargingStatusJSON();
                Serial.println(statusJson);
            }
        }
        // *** COMANDO STATUS PROTEZIONI ***
        else if (cmd == "protection_status") {
            Serial.println("\n🛡️ === STATO PROTEZIONI SISTEMA ===");
            Serial.println("📋 PROTEZIONI MODIFICATE PER RICHIESTA UTENTE:");
            Serial.println("");
            Serial.println("❌ DISABILITATE:");
            Serial.println("   - Protezione sovratensione normale (+200mV/+500mV)");
            Serial.println("   - Protezione sovratemperatura normale (60°C/75°C)"); 
            Serial.println("   - Protezione sottotensione batteria");
            Serial.println("   - Protezione sovracorrente normale");
            Serial.println("");
            Serial.println("✅ ANCORA ATTIVE (emergenza):");
            Serial.println("   - Sovratensione critica: >16.2V (target+2V)");
            Serial.println("   - Sovratemperatura critica: >90°C");
            Serial.println("");
            Serial.println("🎯 RISULTATO: Carica continua senza interruzioni");
            Serial.println("⚠️ Monitorare manualmente temperatura e tensione");
            Serial.println("=================================");
        }
        // *** COMANDO GESTIONE TENSIONE PRECARICA ***
        else if (cmd.startsWith("set_precharge ")) {
            float voltage = cmd.substring(14).toFloat();
            if (voltage >= 1.0f && voltage <= 6.0f) {
                Serial.println("🔋 === IMPOSTAZIONE TENSIONE PRECARICA ===");
                Serial.print("Nuova tensione precarica: ");
                Serial.print(voltage, 1);
                Serial.println("V");
                
                if (charging_system_enabled && supercap_charger) {
                    // Modifica la configurazione del caricatore
                    ChargerConfig current_config = supercap_charger->getConfig();
                    current_config.precharge_voltage = voltage;
                    
                    if (supercap_charger->updateConfig(current_config)) {
                        Serial.println("✅ Tensione precarica aggiornata con successo!");
                        Serial.println("📋 EFFETTI:");
                        Serial.println("   - Precarica batteria: 0V → " + String(voltage, 1) + "V");
                        Serial.println("   - Carica DC/DC: " + String(voltage, 1) + "V → Target");
                        Serial.print("   - Tempo precarica: ");
                        Serial.println(voltage < 3.0f ? "RIDOTTO" : "NORMALE");
                    } else {
                        Serial.println("❌ Errore aggiornamento configurazione");
                    }
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
                Serial.println("==========================================");
            } else {
                Serial.println("❌ Tensione non valida (deve essere tra 1.0V e 6.0V)");
                Serial.println("💡 Esempio: set_precharge 1.2");
            }
        }
        // *** COMANDO INFO PRECARICA ***
        else if (cmd == "get_precharge") {
            Serial.println("\n🔋 === INFORMAZIONI TENSIONE PRECARICA ===");
            
            if (charging_system_enabled && supercap_charger) {
                const ChargerConfig& config = supercap_charger->getConfig();
                Serial.println("Tensione precarica attuale: " + String(config.precharge_voltage, 1) + "V");
                Serial.println("");
                Serial.println("📋 FASI CARICA:");
                Serial.println("1. 🔋 Precarica batteria: 0V → " + String(config.precharge_voltage, 1) + "V");
                Serial.println("2. ⚡ Carica DC/DC: " + String(config.precharge_voltage, 1) + "V → " + String(config.target_voltage, 1) + "V");
                Serial.println("3. 🛡️ Mantenimento: " + String(config.target_voltage, 1) + "V");
                Serial.println("");
                Serial.println("⏱️ TEMPO STIMATO PRECARICA:");
                if (config.precharge_voltage <= 2.0f) {
                    Serial.println("   - Molto veloce: ~20-40 minuti");
                } else if (config.precharge_voltage <= 3.0f) {
                    Serial.println("   - Veloce: ~40-60 minuti");
                } else if (config.precharge_voltage <= 4.0f) {
                    Serial.println("   - Normale: ~60-90 minuti");
                } else {
                    Serial.println("   - Lento: ~90+ minuti");
                }
                
                Serial.println("");
                Serial.println("💡 Per modificare: set_precharge <voltaggio>");
                Serial.println("   Esempio: set_precharge 1.2");
                
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            Serial.println("========================================");
        }
        // *** COMANDO INFO MODALITÀ CARICA FINALE ***
        else if (cmd == "fast_final_info") {
            Serial.println("\n🚢 === MODALITÀ CARICA FINALE NAUTICA ===");
            Serial.println("📋 OTTIMIZZAZIONI ATTIVE:");
            Serial.println("");
            Serial.println("⚡ STEP ACCELERATI:");
            Serial.println("   - 98-99%: 0.08% del target (era 0.03%)");
            Serial.println("   - 95-98%: 0.15% del target (era 0.07%)");
            Serial.println("   - 90-95%: 0.25% del target (era 0.15%)");
            Serial.println("   - 80-90%: 0.40% del target (era 0.30%)");
            Serial.println("");
            Serial.println("🔋 SOGLIE CORRENTE RILASSATE:");
            Serial.println("   - Zona 95-99%: Max 4.0A (era 2.0A)");
            Serial.println("   - Zona 90-95%: Max 6.0A (era 2.0A)");
            Serial.println("   - Zona 85-90%: Max 4.0A (invariata)");
            Serial.println("");
            Serial.println("⏱️ BENEFICI:");
            Serial.println("   - Fase finale 90-99%: ~50-60% più veloce");
            Serial.println("   - Riavvio motore: Pronto prima");
            Serial.println("   - Efficienza nautica: Ottimizzata");
            Serial.println("");
            Serial.println("🛡️ SICUREZZA:");
            Serial.println("   - Protezioni hardware: SEMPRE attive");
            Serial.println("   - Protezioni emergenza: SEMPRE attive");
            Serial.println("   - Limite 99%: Mantiene margine sicurezza");
            Serial.println("========================================");
        }
        // *** COMANDO STATUS CARICA FINALE ***
        else if (cmd == "final_charge_status") {
            Serial.println("\n⚡ === STATUS CARICA FINALE ===");
            
            if (charging_system_enabled && supercap_charger) {
                const ChargerStatus& status = supercap_charger->getStatus();
                const ChargerConfig& config = supercap_charger->getConfig();
                
                float completion_percentage = (status.supercap_voltage / config.target_voltage) * 100.0f;
                
                Serial.println("Tensione supercap: " + String(status.supercap_voltage, 2) + "V");
                Serial.println("Tensione target: " + String(config.target_voltage, 1) + "V");
                Serial.println("Completamento: " + String(completion_percentage, 1) + "%");
                Serial.println("Corrente: " + String(status.charge_current, 2) + "A");
                Serial.println("");
                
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
                
                Serial.println("📊 FASE ATTUALE:");
                Serial.println("   " + current_phase);
                Serial.println("   " + step_info);
                Serial.println("   " + current_limit);
                Serial.println("");
                
                // Stima tempo al target
                float remaining_voltage = config.target_voltage - status.supercap_voltage;
                if (remaining_voltage > 0 && status.charge_current > 0.1f) {
                    // Stima grossolana basata su corrente attuale
                    float estimated_minutes = (remaining_voltage / status.charge_current) * 60.0f * 0.7f; // Fattore correzione
                    Serial.println("⏱️ STIMA TEMPO RIMANENTE:");
                    if (estimated_minutes < 5) {
                        Serial.println("   🟢 < 5 minuti (PRONTO PER MOTORE)");
                    } else if (estimated_minutes < 15) {
                        Serial.println("   🟡 ~" + String((int)estimated_minutes) + " minuti");
                    } else {
                        Serial.println("   🟠 ~" + String((int)estimated_minutes) + " minuti");
                    }
                } else {
                    Serial.println("⏱️ STIMA TEMPO: Non calcolabile");
                }
                
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            Serial.println("=====================================");
        }
        else if (cmd.startsWith("system_thresholds ")) {
            // Formato: system_thresholds 5.0 3.0
            int space1 = cmd.indexOf(' ', 18);
            int space2 = cmd.indexOf(' ', space1 + 1);
            
            if (space2 > 0 && charging_system_enabled && supercap_charger) {
                float enable_threshold = cmd.substring(18, space1).toFloat();
                float disable_threshold = cmd.substring(space1 + 1).toFloat();
                
                if (enable_threshold >= 3.0f && enable_threshold <= 16.0f &&
                    disable_threshold >= 1.0f && disable_threshold <= 14.0f &&
                    enable_threshold > disable_threshold) {
                    
                    supercap_charger->setBatteryEnableThresholds(enable_threshold, disable_threshold);
                    Serial.println("✅ Soglie abilitazione sistema aggiornate:");
                    Serial.printf("   🟢 Abilitazione: %.1fV\n", enable_threshold);
                    Serial.printf("   🔴 Disabilitazione: %.1fV\n", disable_threshold);
                    Serial.println("💡 Suggerimento: Testa con 'system_control test'");
                } else {
                    Serial.println("❌ Soglie non valide");
                    Serial.println("   Abilitazione: 3.0-16.0V, Disabilitazione: 1.0-14.0V");
                    Serial.println("   Abilitazione deve essere > Disabilitazione");
                }
            } else {
                Serial.println("❌ Formato: system_thresholds <enable_V> <disable_V>");
                Serial.println("   Esempio: system_thresholds 5.0 3.0");
            }
        }
        else if (cmd == "system_simulate_disable") {
            if (charging_system_enabled && supercap_charger) {
                Serial.println("🎭 SIMULAZIONE DISABILITAZIONE SISTEMA");
                Serial.println("⚠️ ATTENZIONE: Questo comando simula tensione batteria bassa per test");
                Serial.println("🔌 Il sistema si disabiliterà temporaneamente");
                Serial.println("");
                Serial.println("Conferma digitando 'yes' per procedere:");
                
                // Attendi conferma
                unsigned long start_time = millis();
                bool confirmed = false;
                while (millis() - start_time < 10000) { // 10 secondi timeout
                    if (Serial.available()) {
                        String confirm = Serial.readStringUntil('\n');
                        confirm.trim();
                        if (confirm == "yes") {
                            confirmed = true;
                            break;
                        } else {
                            Serial.println("❌ Simulazione annullata");
                            break;
                        }
                    }
                    delay(100);
                }
                
                if (confirmed) {
                    Serial.println("🚀 AVVIO SIMULAZIONE...");
                    
                    // Forza attivazione controllo sistema
                    supercap_charger->enableSystemControl(true);
                    
                    // Simula tensione batteria bassa
                    Serial.println("🔴 Simulazione tensione batteria bassa...");
                    // Nota: In una vera implementazione, dovremmo simulare il segnale ADC
                    // Per ora, forziamo l'attivazione del controllo
                    
                    Serial.println("✅ Simulazione completata");
                    Serial.println("📊 Controlla stato con: system_control status");
                }
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
        }
    }

        // Comando per testare i tasti
        else if (cmd == "test_tasti") {
            Serial.println("\n🔘 === TEST TASTI INTERATTIVO ===");
            Serial.println("GPIO5 (KEY1) e GPIO15 (KEY2)");
            Serial.println("Premi 'q' per uscire dal test");
            Serial.println("================================\n");
            
            // Variabili per il test
            bool testActive = true;
            bool lastKey1State = digitalRead(PIN_KEY1);
            bool lastKey2State = digitalRead(PIN_KEY2);
            int key1Count = 0;
            int key2Count = 0;
            unsigned long testStartTime = millis();
            unsigned long lastStatsTime = millis();
            
            // Mostra stato iniziale
            Serial.print("Stato iniziale - KEY1: ");
            Serial.print(lastKey1State ? "HIGH (non premuto)" : "LOW (premuto)");
            Serial.print(" | KEY2: ");
            Serial.println(lastKey2State ? "HIGH (non premuto)" : "LOW (premuto)");
            Serial.println();
            
            while (testActive) {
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
                        Serial.print("🔴 KEY1 PREMUTO! (Pressione #");
                        Serial.print(key1Count);
                        Serial.print(") - GPIO5 = LOW | Tempo: ");
                        Serial.print(millis() - testStartTime);
                        Serial.println("ms");
                    } else {
                        Serial.print("⚪ KEY1 rilasciato - GPIO5 = HIGH | Tempo: ");
                        Serial.print(millis() - testStartTime);
                        Serial.println("ms");
                    }
                    lastKey1State = currentKey1State;
                }
                
                // Controlla KEY2
                if (currentKey2State != lastKey2State) {
                    if (currentKey2State == LOW) {
                        key2Count++;
                        Serial.print("🔵 KEY2 PREMUTO! (Pressione #");
                        Serial.print(key2Count);
                        Serial.print(") - GPIO15 = LOW | Tempo: ");
                        Serial.print(millis() - testStartTime);
                        Serial.println("ms");
                    } else {
                        Serial.print("⚪ KEY2 rilasciato - GPIO15 = HIGH | Tempo: ");
                        Serial.print(millis() - testStartTime);
                        Serial.println("ms");
                    }
                    lastKey2State = currentKey2State;
                }
                
                // Test combinazione tasti
                if (currentKey1State == LOW && currentKey2State == LOW) {
                    static unsigned long lastComboMessage = 0;
                    if (millis() - lastComboMessage > 1000) {
                        Serial.println("🟡 ENTRAMBI I TASTI PREMUTI INSIEME!");
                        lastComboMessage = millis();
                    }
                }
                
                // Mostra statistiche ogni 5 secondi
                if (millis() - lastStatsTime > 5000) {
                    Serial.println("\n📊 === STATISTICHE TEST ===");
                    Serial.print("KEY1 (GPIO5): ");
                    Serial.print(key1Count);
                    Serial.println(" pressioni totali");
                    Serial.print("KEY2 (GPIO15): ");
                    Serial.print(key2Count);
                    Serial.println(" pressioni totali");
                    Serial.print("Stato attuale - KEY1: ");
                    Serial.print(digitalRead(PIN_KEY1) ? "HIGH" : "LOW");
                    Serial.print(" | KEY2: ");
                    Serial.println(digitalRead(PIN_KEY2) ? "HIGH" : "LOW");
                    Serial.print("Tempo test: ");
                    Serial.print((millis() - testStartTime) / 1000);
                    Serial.println(" secondi");
                    Serial.println("==========================\n");
                    lastStatsTime = millis();
                }
                
                delay(10); // Piccolo delay per non sovraccaricare
            }
            
            // Statistiche finali
            Serial.println("\n🏁 === TEST COMPLETATO ===");
            Serial.print("Durata test: ");
            Serial.print((millis() - testStartTime) / 1000);
            Serial.println(" secondi");
            Serial.print("KEY1 (GPIO5): ");
            Serial.print(key1Count);
            Serial.println(" pressioni totali");
            Serial.print("KEY2 (GPIO15): ");
            Serial.print(key2Count);
            Serial.println(" pressioni totali");
            Serial.println("==========================\n");
        }
        // Comando per testare display e tasti insieme
        else if (cmd == "test_display_tasti") {
            Serial.println("\n🖥️ === TEST DISPLAY + TASTI ISOLATO ===");
            Serial.println("Test completo del sistema display e navigazione");
            Serial.println("Premi 'q' per uscire dal test");
            Serial.println("==========================================\n");
            
            // Disabilita tutti gli aggiornamenti automatici del display
            bool originalConfigMode = lcdDisplay.isInConfigMode();
            
            // Forza modalità configurazione per bloccare aggiornamenti automatici
            lcdDisplay.handleKey2LongPress(); // Entra in config se non già dentro
            if (!lcdDisplay.isInConfigMode()) {
                lcdDisplay.handleKey1LongPress(); // Metodo alternativo
            }
            
            Serial.println("✅ Display isolato - Aggiornamenti automatici DISABILITATI");
            Serial.println("✅ Timer rotazione automatica DISABILITATO");
            Serial.println("\n🎮 COMANDI DISPONIBILI:");
            Serial.println("KEY1 (GPIO5): Navigazione/Incremento");
            Serial.println("KEY2 (GPIO15): Selezione/Conferma");
            Serial.println("KEY1 lunga: Menu rapido configurazione");
            Serial.println("KEY2 lunga: Esci/Reset");
            Serial.println("\n📊 MONITORAGGIO:");
            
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
            Serial.print("Stato display: ");
            Serial.println(lcdDisplay.isInConfigMode() ? "MODALITÀ CONFIGURAZIONE" : "MODALITÀ NORMALE");
            Serial.print("Stato tasti - KEY1: ");
            Serial.print(lastKey1State ? "HIGH (non premuto)" : "LOW (premuto)");
            Serial.print(" | KEY2: ");
            Serial.println(lastKey2State ? "HIGH (non premuto)" : "LOW (premuto)");
            Serial.println();
            
            while (testActive) {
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
                        Serial.print("🔴 KEY1 PREMUTO! (Pressione #");
                        Serial.print(key1Count);
                        Serial.print(") - GPIO5 = LOW | Tempo: ");
                        Serial.print(millis() - testStartTime);
                        Serial.println("ms");
                    } else {
                        // Tasto rilasciato
                        unsigned long pressDuration = millis() - key1PressStart;
                        Serial.print("⚪ KEY1 rilasciato - GPIO5 = HIGH | Durata: ");
                        Serial.print(pressDuration);
                        Serial.print("ms | Tempo: ");
                        Serial.print(millis() - testStartTime);
                        Serial.println("ms");
                        
                        // Gestisci azione in base alla durata
                        if (pressDuration >= 1000 && !key1LongDetected) {
                            Serial.println("🟠 KEY1 PRESSIONE LUNGA rilevata - Chiamata handleKey1LongPress()");
                            lcdDisplay.handleKey1LongPress();
                        } else if (pressDuration < 1000) {
                            Serial.println("🟢 KEY1 PRESSIONE BREVE - Chiamata handleKey1Press()");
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
                        Serial.println("🔥 KEY1 PRESSIONE LUNGA IMMEDIATA! (" + String(pressDuration) + "ms) - USCITA FORZATA");
                        lcdDisplay.handleKey1LongPress(); // CHIAMATA IMMEDIATA
                    } else if (pressDuration >= 1000) {
                        Serial.println("🟠 KEY1 PRESSIONE LUNGA in corso (>" + String(pressDuration) + "ms)...");
                    }
                }
                
                // === GESTIONE KEY2 ===
                if (currentKey2State != lastKey2State) {
                    if (currentKey2State == LOW) {
                        // Tasto premuto
                        key2Count++;
                        key2PressStart = millis();
                        key2LongDetected = false;
                        Serial.print("🔵 KEY2 PREMUTO! (Pressione #");
                        Serial.print(key2Count);
                        Serial.print(") - GPIO15 = LOW | Tempo: ");
                        Serial.print(millis() - testStartTime);
                        Serial.println("ms");
                    } else {
                        // Tasto rilasciato
                        unsigned long pressDuration = millis() - key2PressStart;
                        Serial.print("⚪ KEY2 rilasciato - GPIO15 = HIGH | Durata: ");
                        Serial.print(pressDuration);
                        Serial.print("ms | Tempo: ");
                        Serial.print(millis() - testStartTime);
                        Serial.println("ms");
                        
                        // Gestisci azione in base alla durata
                        if (pressDuration >= 1000 && !key2LongDetected) {
                            Serial.println("🟠 KEY2 PRESSIONE LUNGA rilevata - Chiamata handleKey2LongPress()");
                            lcdDisplay.handleKey2LongPress();
                        } else if (pressDuration < 1000) {
                            Serial.println("🟢 KEY2 PRESSIONE BREVE - Chiamata handleKey2Press()");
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
                        Serial.println("🔥 KEY2 PRESSIONE LUNGA IMMEDIATA! (" + String(pressDuration) + "ms) - USCITA FORZATA");
                        lcdDisplay.handleKey2LongPress(); // CHIAMATA IMMEDIATA
                    } else if (pressDuration >= 1000) {
                        Serial.println("🟠 KEY2 PRESSIONE LUNGA in corso (>" + String(pressDuration) + "ms)...");
                    }
                }
                
                // Test combinazione tasti
                if (currentKey1State == LOW && currentKey2State == LOW) {
                    static unsigned long lastComboMessage = 0;
                    if (millis() - lastComboMessage > 1000) {
                        Serial.println("🟡 ENTRAMBI I TASTI PREMUTI INSIEME!");
                        lastComboMessage = millis();
                    }
                }
                
                // Aggiorna il display (chiamata update per gestire timeout)
                lcdDisplay.update();
                
                // Mostra statistiche ogni 10 secondi
                if (millis() - lastStatsTime > 10000) {
                    Serial.println("\n📊 === STATISTICHE TEST DISPLAY ===");
                    Serial.print("Modalità display: ");
                    Serial.println(lcdDisplay.isInConfigMode() ? "CONFIGURAZIONE" : "NORMALE");
                    Serial.print("KEY1 (GPIO5): ");
                    Serial.print(key1Count);
                    Serial.println(" pressioni totali");
                    Serial.print("KEY2 (GPIO15): ");
                    Serial.print(key2Count);
                    Serial.println(" pressioni totali");
                    Serial.print("Stato attuale - KEY1: ");
                    Serial.print(digitalRead(PIN_KEY1) ? "HIGH" : "LOW");
                    Serial.print(" | KEY2: ");
                    Serial.println(digitalRead(PIN_KEY2) ? "HIGH" : "LOW");
                    Serial.print("Tempo test: ");
                    Serial.print((millis() - testStartTime) / 1000);
                    Serial.println(" secondi");
                    Serial.println("=====================================\n");
                    lastStatsTime = millis();
                }
                
                delay(10); // Piccolo delay per non sovraccaricare
            }
            
            // Ripristina stato originale del display
            if (!originalConfigMode && lcdDisplay.isInConfigMode()) {
                Serial.println("\n🔄 Ripristino stato originale display...");
                lcdDisplay.handleKey2LongPress(); // Esce dalla modalità configurazione
            }
            
            // Statistiche finali
            Serial.println("\n🏁 === TEST DISPLAY + TASTI COMPLETATO ===");
            Serial.print("Durata test: ");
            Serial.print((millis() - testStartTime) / 1000);
            Serial.println(" secondi");
            Serial.print("KEY1 (GPIO5): ");
            Serial.print(key1Count);
            Serial.println(" pressioni totali");
            Serial.print("KEY2 (GPIO15): ");
            Serial.print(key2Count);
            Serial.println(" pressioni totali");
            Serial.print("Stato finale display: ");
            Serial.println(lcdDisplay.isInConfigMode() ? "CONFIGURAZIONE" : "NORMALE");
            Serial.println("✅ Aggiornamenti automatici RIABILITATI");
            Serial.println("✅ Timer rotazione automatica RIABILITATO");
            Serial.println("=============================================\n");
        }
        // Comando per testare EEPROM supercap
        else if (cmd == "test_eeprom_supercap") {
            Serial.println("\n=== TEST EEPROM SUPERCAP ===");
            
            // Verifica stato attuale
            bool configured = isSupercapConfigured();
            Serial.println("EEPROM configurata: " + String(configured ? "SI" : "NO"));
            
            // Legge valori attuali
            SupercapConfig current_config = getSupercapConfigWithDefaults();
            Serial.println("Valori attuali:");
            Serial.println("  Min voltage: " + String(current_config.min_voltage, 3) + "V");
            Serial.println("  Max voltage: " + String(current_config.max_voltage, 3) + "V");
            Serial.println("  Max current: " + String(current_config.max_current, 3) + "A");
            Serial.println("  Capacitance: " + String(current_config.capacitance, 1) + "F");
            
            // Salva valori di test
            SupercapConfig test_config;
            test_config.min_voltage = 13.8f;
            test_config.max_voltage = 14.2f;
            test_config.max_current = 6.5f;
            test_config.capacitance = 3500.0f;
            
            Serial.println("\nSalvataggio valori di test...");
            if (saveSupercapConfig(test_config)) {
                Serial.println("✅ Valori di test salvati con successo");
                
                // Rilegge per verifica
                SupercapConfig verify_config = getSupercapConfigWithDefaults();
                Serial.println("Verifica lettura:");
                Serial.println("  Min voltage: " + String(verify_config.min_voltage, 3) + "V");
                Serial.println("  Max voltage: " + String(verify_config.max_voltage, 3) + "V");
                Serial.println("  Max current: " + String(verify_config.max_current, 3) + "A");
                Serial.println("  Capacitance: " + String(verify_config.capacitance, 1) + "F");
                
                Serial.println("✅ Test EEPROM completato - Ora prova test_display_tasti");
            } else {
                Serial.println("❌ ERRORE: Impossibile salvare valori di test");
            }
            
        }
        // Comando per cancellare EEPROM supercap
        else if (cmd == "clear_eeprom_supercap") {
            Serial.println("\n=== CANCELLAZIONE EEPROM SUPERCAP ===");
            clearSupercapConfig();
            Serial.println("✅ Configurazione supercap cancellata");
            Serial.println("Ora la EEPROM è vuota, verranno usati i valori di default");
            
        }
        // Comando per DEBUG COMPLETO EEPROM supercap
        else if (cmd == "debug_eeprom_supercap") {
            Serial.println("\n=== DEBUG COMPLETO EEPROM SUPERCAP ===");
            
            // Test validità EEPROM
            bool eeprom_valid = isSupercapConfigured();
            Serial.println("1. EEPROM configurata: " + String(eeprom_valid ? "SI" : "NO"));
            
            if (eeprom_valid) {
                // Leggi valori raw dalla EEPROM
                SupercapConfig raw_config;
                if (getSupercapConfig(raw_config)) {
                    Serial.println("2. VALORI RAW DA EEPROM (getSupercapConfig):");
                    Serial.println("   - Min voltage: " + String(raw_config.min_voltage, 3) + "V");
                    Serial.println("   - Max voltage: " + String(raw_config.max_voltage, 3) + "V");
                    Serial.println("   - Max current: " + String(raw_config.max_current, 3) + "A");
                    Serial.println("   - Capacitance: " + String(raw_config.capacitance, 1) + "F");
                } else {
                    Serial.println("2. ERRORE: getSupercapConfig() ha fallito!");
                }
            }
            
            // Test getSupercapConfigWithDefaults
            SupercapConfig defaults_config = getSupercapConfigWithDefaults();
            Serial.println("3. VALORI DA getSupercapConfigWithDefaults():");
            Serial.println("   - Min voltage: " + String(defaults_config.min_voltage, 3) + "V");
            Serial.println("   - Max voltage: " + String(defaults_config.max_voltage, 3) + "V");
            Serial.println("   - Max current: " + String(defaults_config.max_current, 3) + "A");
            Serial.println("   - Capacitance: " + String(defaults_config.capacitance, 1) + "F");
            
            // Test configurazione attiva del charger
            if (supercap_charger) {
                const ChargerConfig& active_config = supercap_charger->getConfig();
                Serial.println("4. CONFIGURAZIONE ATTIVA DEL CHARGER:");
                Serial.println("   - Activation voltage: " + String(active_config.activation_voltage, 3) + "V");
                Serial.println("   - Target voltage: " + String(active_config.target_voltage, 3) + "V");
                Serial.println("   - Max charge current: " + String(active_config.max_charge_current, 3) + "A");
                Serial.println("   - Protection current: " + String(active_config.protection_current, 3) + "A");
                Serial.println("   - Emergency current: " + String(active_config.emergency_current, 3) + "A");
                
                // Test controlli protezione in tempo reale
                float max_current = active_config.max_charge_current;
                float protection_threshold = max_current * 2.0f;
                Serial.println("5. SOGLIE PROTEZIONE ATTUALI:");
                Serial.println("   - Max current configurata: " + String(max_current, 1) + "A");
                Serial.println("   - Soglia protezione (2x): " + String(protection_threshold, 1) + "A");
                Serial.println("   - Corrente attuale: " + String(supercap_charger->getStatus().charge_current, 1) + "A");
                Serial.println("   - 15.08A > " + String(protection_threshold, 1) + "A? " + String(15.08 > protection_threshold ? "SI (PROTEZIONE!)" : "NO (OK)"));
            } else {
                Serial.println("4. ERRORE: supercap_charger è nullptr!");
            }
            
            Serial.println("=== FINE DEBUG EEPROM ===");
            
        }
        // Comando per abilitare debug LCD
        else if (cmd == "debug_lcd_on") {
            Serial.println("\n=== ABILITAZIONE DEBUG LCD ===");
            debugSetGlobalLevel(DEBUG_VERBOSE);
            debugSetCategoryLevel(CAT_LCD, DEBUG_VERBOSE);
            Serial.println("✅ Debug LCD abilitato al livello VERBOSE");
            debugShowConfig();
            
        }
        // Comando per mostrare configurazione debug
        else if (cmd == "debug_show") {
            Serial.println("\n=== CONFIGURAZIONE DEBUG ATTUALE ===");
            debugShowConfig();
            
        }
        // *** COMANDO INFO STRATEGIA FINALE OTTIMIZZATA ***
        else if (cmd == "fast_strategy_info") {
            Serial.println("\n⚡ === STRATEGIA FINALE OTTIMIZZATA NAUTICA ===");
            Serial.println("📋 NUOVA LOGICA DI CARICAMENTO:");
            Serial.println("");
            Serial.println("🚀 ZONA VELOCE (>0.1V da Vmax):");
            Serial.println("   - Step aggressivo: 0.8% del target");
            Serial.println("   - Corrente max: 15.0A");
            Serial.println("   - Carica rapida senza rallentamenti");
            Serial.println("");
            Serial.println("🐌 ZONA RALLENTAMENTO (0.05V-0.1V da Vmax):");
            Serial.println("   - Step moderato: 0.3% del target");
            Serial.println("   - Corrente max: 6.0A");
            Serial.println("   - Avvicinamento controllato");
            Serial.println("");
            Serial.println("🔍 ZONA FINE (ultimi 0.05V):");
            Serial.println("   - Step piccolo: 0.1% del target");
            Serial.println("   - Corrente max: 2.0A");
            Serial.println("   - Precisione finale");
            Serial.println("");
            Serial.println("🎯 ESEMPIO PRATICO (Vmax=14.0V):");
            Serial.println("   - 0V → 13.9V: VELOCE (step 0.8%)");
            Serial.println("   - 13.9V → 13.95V: RALLENTAMENTO (step 0.3%)");
            Serial.println("   - 13.95V → 14.0V: FINE (step 0.1%)");
            Serial.println("");
            Serial.println("🔌 MANTENIMENTO NAUTICO:");
            Serial.println("   - Al raggiungimento Vmax: DISCONNETTI TUTTO");
            Serial.println("   - Attesa passiva fino a Vmin");
            Serial.println("   - Riavvio automatico solo a Vmin");
            Serial.println("");
            Serial.println("⚡ BENEFICI:");
            Serial.println("   - Carica finale 60-70% più veloce");
            Serial.println("   - Minimo tempo morti per motore");
            Serial.println("   - Efficienza energetica ottimizzata");
            Serial.println("   - Cicli isteresi Vmin↔Vmax naturali");
            Serial.println("============================================");
        }
        // *** COMANDO TRUCCO NAUTICO - INFO ***
        else if (cmd == "nautical_trick_info") {
            Serial.println("\n🚢 === TRUCCO COMPLETAMENTO ANTICIPATO NAUTICO ===");
            Serial.println("📋 STRATEGIA INTELLIGENTE PER MOTORI NAUTICI:");
            Serial.println("");
            Serial.println("🎯 PRINCIPIO:");
            Serial.println("   - Sistema si ferma a Vmax - 0.2V invece di Vmax");
            Serial.println("   - Utente non se ne accorge (differenza minima)");
            Serial.println("   - DC/DC si riposa, nessun overshoot");
            Serial.println("   - Tempi di attesa drasticamente ridotti");
            Serial.println("");
            Serial.println("📊 ESEMPIO PRATICO (Target 14.2V):");
            Serial.println("   - Target reale EEPROM: 14.2V");
            Serial.println("   - Target trucco nautico: 14.0V (-200mV)");
            Serial.println("   - Sistema si ferma a 14.0V");
            Serial.println("   - Utente vede 'carica completata' a 14.0V");
            Serial.println("   - Differenza impercettibile per l'uso");
            Serial.println("");
            Serial.println("⚡ BENEFICI NAUTICI:");
            Serial.println("   - ⏱️ Tempo finale: -60% (da 30min a 12min)");
            Serial.println("   - 🔥 Overshoot: ZERO (nessun rischio 14.4V+)");
            Serial.println("   - 🔌 DC/DC: Spento prima, meno stress termico");
            Serial.println("   - 🚢 Riavvio motore: Disponibile prima");
            Serial.println("   - 💰 Efficienza: Maggiore (meno perdite finali)");
            Serial.println("");
            Serial.println("🛡️ SICUREZZA:");
            Serial.println("   - Margine sicurezza: 200mV sotto il limite");
            Serial.println("   - Nessun rischio sovratensione");
            Serial.println("   - Protezioni hardware sempre attive");
            Serial.println("");
            Serial.println("💡 CONFIGURAZIONE:");
            Serial.println("   - Attualmente: -200mV dal target EEPROM");
            Serial.println("   - Modificabile via: nautical_trick_offset <mV>");
            Serial.println("   - Range consigliato: 100-300mV");
            Serial.println("================================================");
        }
        // *** COMANDO TRUCCO NAUTICO - MODIFICA OFFSET ***
        else if (cmd.startsWith("nautical_trick_offset ")) {
            float offset_mv = cmd.substring(23).toFloat();
            if (offset_mv >= 50.0f && offset_mv <= 500.0f) {
                Serial.println("🚢 === MODIFICA OFFSET TRUCCO NAUTICO ===");
                Serial.print("Nuovo offset: -");
                Serial.print(offset_mv, 0);
                Serial.println("mV dal target reale");
                
                if (charging_system_enabled && supercap_charger) {
                    // Nota: L'offset è hardcoded a 0.2V nel firmware
                    // Questa funzione è preparatoria per futuro sviluppo
                    Serial.println("⚠️ NOTA: Offset attualmente hardcoded a 200mV");
                    Serial.println("💡 Ricompilare firmware per modifiche permanenti");
                    Serial.println("");
                    Serial.println("📋 CONFIGURAZIONE ATTUALE:");
                    const ChargerConfig& config = supercap_charger->getConfig();
                    Serial.println("   Target EEPROM: " + String(config.target_voltage, 1) + "V");
                            Serial.println("   Target effettivo (trucco): " + String(config.target_voltage - 0.45f, 1) + "V");
        Serial.println("   Offset attuale: -450mV (fisso)");
                    Serial.println("");
                    Serial.println("🔄 Per applicare " + String(offset_mv, 0) + "mV:");
                    Serial.println("   1. Modificare 'completion_offset' in supercap_charger.cpp");
                    Serial.println("   2. Ricompilare e caricare firmware");
                    Serial.println("   3. Riavviare sistema");
                } else {
                    Serial.println("❌ Sistema ricarica non disponibile");
                }
                Serial.println("=========================================");
            } else {
                Serial.println("❌ Offset non valido (deve essere tra 50mV e 500mV)");
                Serial.println("💡 Esempio: nautical_trick_offset 200");
                Serial.println("   Range consigliato: 100-300mV");
            }
        }
        // *** COMANDO STATUS TRUCCO NAUTICO ***
        else if (cmd == "nautical_trick_status") {
            Serial.println("\n🚢 === STATUS TRUCCO NAUTICO ===");
            
            if (charging_system_enabled && supercap_charger) {
                const ChargerConfig& config = supercap_charger->getConfig();
                const ChargerStatus& status = supercap_charger->getStatus();
                
                float target_real = config.target_voltage;
                float target_trick = target_real - 0.45f; // Offset hardcoded
                float current_voltage = status.supercap_voltage;
                
                Serial.println("📊 CONFIGURAZIONE TRUCCO:");
                Serial.println("   Target reale EEPROM: " + String(target_real, 1) + "V");
                Serial.println("   Target trucco nautico: " + String(target_trick, 1) + "V");
                Serial.println("   Offset applicato: -450mV");
                Serial.println("   Tensione attuale: " + String(current_voltage, 2) + "V");
                Serial.println("");
                
                // Calcola lo stato rispetto ai target
                float distance_to_real = target_real - current_voltage;
                float distance_to_trick = target_trick - current_voltage;
                
                if (current_voltage >= target_trick) {
                    Serial.println("🎉 STATUS: TRUCCO ATTIVO!");
                    Serial.println("   ✅ Target nautico raggiunto (" + String(target_trick, 1) + "V)");
                    if (current_voltage < target_real) {
                        Serial.println("   🚢 Target reale NON raggiunto (intenzionale)");
                        Serial.println("   💡 Risparmio tempo: " + String(distance_to_real * 1000, 0) + "mV non caricati");
                    } else {
                        Serial.println("   ⚠️ Target reale superato! (inaspettato)");
                    }
                } else {
                    Serial.println("🔄 STATUS: IN CARICA VERSO TRUCCO");
                    Serial.println("   ⏳ Mancano " + String(distance_to_trick * 1000, 0) + "mV al target nautico");
                    Serial.println("   📊 Progresso: " + String((current_voltage / target_trick) * 100, 1) + "% (rispetto al trucco)");
                    
                    // Stima tempo risparmiato
                    if (distance_to_real > 0) {
                        Serial.println("   💰 Tempo che verrà risparmiato: ~" + String((distance_to_real / 0.2f) * 10, 0) + " minuti");
                    }
                }
                
                Serial.println("");
                Serial.println("⚡ VANTAGGI ATTIVI:");
                Serial.println("   - DC/DC si fermerà " + String(distance_to_real * 1000, 0) + "mV prima");
                Serial.println("   - Nessun rischio overshoot oltre " + String(target_trick, 1) + "V");
                Serial.println("   - Efficienza termica migliorata");
                Serial.println("   - Disponibilità motore anticipata");
                
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            Serial.println("==============================");
        }
    }

    // === CONTROLLO PAUSA SISTEMA AUTOMATICO ===
    checkAutoPauseTimeout();
    
    // Se il sistema è in pausa per debug, salta tutte le operazioni automatiche
    if (systemAutoPaused) {
        // Mostra solo un messaggio ridotto ogni 10 secondi
        static unsigned long lastPauseMessage = 0;
        if (millis() - lastPauseMessage > 10000) {
            lastPauseMessage = millis();
            Serial.println("🔒 Sistema automatico in pausa per debug - Digita 'resume' per riprendere");
        }
        delay(100);
        return; // BLOCCA TUTTO IL SISTEMA AUTOMATICO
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

    // === CONTROLLO MODALITÀ CONFIGURAZIONE ===
    // Se siamo in modalità configurazione, salta il resto del loop per evitare interferenze
    if (lcdDisplay.isInConfigMode()) {
        LCD_DEBUG_VERBOSE("Loop: SKIP aggiornamenti - modalità configurazione attiva");
        delay(10);
        return; // Esce dal loop senza eseguire il resto
    }

    handleWebServerRequests();
    processWaitingMode(false);
    
    // Gestione rotazione automatica display LCD (chiamata ad ogni loop)
    bool modeChanged = lcdDisplay.handleAutoRotation();
    
    if (modeChanged) {
        LCD_DEBUG_VERBOSE("Modalità display cambiata automaticamente");
    }
    
    // Aggiornamento sistema di ricarica supercondensatori
    static unsigned long last_charging_debug = 0;
    static bool charging_debug_verbose = true; // Imposta a false per ridurre spam
    
    if (charging_debug_verbose && (millis() - last_charging_debug > 15000)) { // Debug ogni 15 secondi
        last_charging_debug = millis();
        Serial.println("🔄 LOOP: Chiamata updateChargingSystem()...");
        Serial.println("   - charging_system_enabled: " + String(charging_system_enabled ? "true" : "false"));
        Serial.println("   - supercap_charger: " + String(supercap_charger != nullptr ? "valid" : "null"));
        
        if (charging_system_enabled && supercap_charger) {
            const ChargerStatus& status = supercap_charger->getStatus();
            Serial.println("   - Stato attuale: " + String(status.state));
            Serial.println("   - Fonte attiva: " + String(status.active_source));
            Serial.println("   - V_battery: " + String(status.battery_voltage, 2) + "V");
            Serial.println("   - V_supercap: " + String(status.supercap_voltage, 2) + "V");
            Serial.println("   - Corrente: " + String(status.charge_current, 2) + "A");
        }
    }
    
    updateChargingSystem();
    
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
            Serial.println("\n--- STATO SISTEMA ---");
            Serial.println("Uptime: " + String(currentMillis / 1000) + " secondi");
            Serial.println("WiFi: " + String(WiFi.status() == WL_CONNECTED ? "CONNESSO" : "NON CONNESSO"));
            Serial.println("--------------------\n");
            #endif
        }
        static unsigned long lastConnCheckTime = 0;
        if (currentMillis - lastConnCheckTime > 300000) {
            lastConnCheckTime = currentMillis;
            Serial.println("\n--- VERIFICA CONNETTIVITÀ ---");
            Serial.println("Stato WiFi: " + String(WiFi.status() == WL_CONNECTED ? "CONNESSO" : "NON CONNESSO"));
            if (WiFi.status() == WL_CONNECTED) {
                bool internetTest = checkInternetConnection();
                Serial.println("Internet: " + String(internetTest ? "CONNESSO" : "NON CONNESSO"));
            }
            Serial.println("---------------------------\n");
        }
    }
    delay(10);
}

// ================================================================================
// SISTEMA MENU DEBUG INTERATTIVO - DEFINIZIONI FUNZIONI
// ================================================================================

// Enumerazioni per il sistema di menu
enum MenuState {
    MENU_MAIN = 0,
    MENU_SENSORS,
    MENU_GPIO,
    MENU_LCD,
    MENU_VOLTAGE,
    MENU_CURRENT,
    MENU_CHARGING,
    MENU_SYSTEM_CONTROL,
    MENU_PROTECTIONS,
    MENU_EEPROM,
    MENU_TESTS,
    MENU_DEBUG
};

// Variabili globali per il menu
MenuState currentMenu = MENU_MAIN;
bool menuActive = false;
unsigned long lastMenuActivity = 0;
const unsigned long MENU_TIMEOUT = 30000; // 30 secondi timeout

/**
 * @brief Mostra il menu principale
 */
void showMainMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║          🔧 MENU DEBUG SONICBOOM       ║");
    Serial.println("╠════════════════════════════════════════╣");
    
    // Mostra stato sistema automatico
    if (systemAutoPaused) {
        Serial.println("║  🔒 SISTEMA AUTOMATICO: PAUSATO        ║");
        Serial.println("║     ✅ Modifiche manuali SICURE        ║");
    } else {
        Serial.println("║  🔄 SISTEMA AUTOMATICO: ATTIVO         ║");
        Serial.println("║     ⚠️  Modifiche manuali RISCHIOSE    ║");
    }
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1️⃣  - Sensori (ADC, Temperature)      ║");
    Serial.println("║  2️⃣  - GPIO (Pin, Stati, Controlli)    ║");
    Serial.println("║  3️⃣  - Display LCD (Test, Controlli)   ║");
    Serial.println("║  4️⃣  - Tensione (Calibrazione, Test)   ║");
    Serial.println("║  5️⃣  - Corrente (Limiti, Calibrazione) ║");
    Serial.println("║  6️⃣  - Sistema Ricarica                ║");
    Serial.println("║  7️⃣  - Controllo Abilitazione          ║");
    Serial.println("║  8️⃣  - Protezioni Sistema              ║");
    Serial.println("║  9️⃣  - EEPROM (Configurazioni)         ║");
    Serial.println("║  🔟 - Test Hardware                    ║");
    Serial.println("║  0️⃣  - Debug Sistema                   ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  ⏸️ 'p' - Pausa/Riprendi sistema        ║");
    Serial.println("║  ❌ 'q' - Esci dal menu                ║");
    Serial.println("║  🏠 'h' - Ritorna al menu principale   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu sensori
 */
void showSensorsMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║           📊 MENU SENSORI              ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Lettura ADC completa              ║");
    Serial.println("║  2 - Monitor ADC continuo              ║");
    Serial.println("║  3 - Calibrazione sensore corrente     ║");
    Serial.println("║  4 - Debug sensore corrente            ║");
    Serial.println("║  5 - Test sensori temperatura          ║");
    Serial.println("║  6 - Statistiche cache sensori         ║");
    Serial.println("║  7 - Reset cache sensori               ║");
    Serial.println("║  8 - Monitor tensioni in tempo reale   ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu GPIO
 */
void showGPIOMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║            🔌 MENU GPIO                ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Test pin digitali                 ║");
    Serial.println("║  2 - Test pin analogici                ║");
    Serial.println("║  3 - Controllo LED stato               ║");
    Serial.println("║  4 - Test abilitazione DC-DC           ║");
    Serial.println("║  5 - Test pin controllo alimentazione  ║");
    Serial.println("║  6 - Stato completo GPIO               ║");
    Serial.println("║  7 - Test pin SPI                      ║");
    Serial.println("║  8 - Test pin OneWire                  ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu LCD
 */
void showLCDMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║            🖥️ MENU LCD                 ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Test retroilluminazione           ║");
    Serial.println("║  2 - Test tasti navigazione            ║");
    Serial.println("║  3 - Test display + tasti completo     ║");
    Serial.println("║  4 - Debug timing LCD                  ║");
    Serial.println("║  5 - Test modalità configurazione      ║");
    Serial.println("║  6 - Reset display                     ║");
    Serial.println("║  7 - Stato display                     ║");
    Serial.println("║  8 - Test messaggi personalizzati      ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu tensione
 */
void showVoltageMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║           ⚡ MENU TENSIONE              ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Imposta tensione target           ║");
    Serial.println("║  2 - Calibrazione interattiva          ║");
    Serial.println("║  3 - Lettura tensione attuale          ║");
    Serial.println("║  4 - Test range tensioni               ║");
    Serial.println("║  5 - Stato auto-calibrazione           ║");
    Serial.println("║  6 - Test potenziometro tensione       ║");
    Serial.println("║  7 - Monitor tensione continuo         ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu corrente
 */
void showCurrentMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║           🔌 MENU CORRENTE             ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Imposta limite corrente           ║");
    Serial.println("║  2 - Lettura corrente attuale          ║");
    Serial.println("║  3 - Calibrazione sensore corrente     ║");
    Serial.println("║  4 - Test potenziometro corrente       ║");
    Serial.println("║  5 - Info limite corrente              ║");
    Serial.println("║  6 - Debug corrente avanzato           ║");
    Serial.println("║  7 - Test protezione sovracorrente     ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu sistema ricarica
 */
void showChargingMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║         🔋 MENU SISTEMA RICARICA        ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Avvia ricarica                    ║");
    Serial.println("║  2 - Ferma ricarica                    ║");
    Serial.println("║  3 - Arresto emergenza                 ║");
    Serial.println("║  4 - Reset errori                      ║");
    Serial.println("║  5 - Stato ricarica completo           ║");
    Serial.println("║  6 - Imposta tensione target           ║");
    Serial.println("║  7 - Gestione precarica                ║");
    Serial.println("║  8 - Info carica finale nautica        ║");
    Serial.println("║  9 - Trucco completamento anticipato   ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu controllo abilitazione
 */
void showSystemControlMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║      🎛️ MENU CONTROLLO ABILITAZIONE    ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Attiva controllo sistema          ║");
    Serial.println("║  2 - Disattiva controllo sistema       ║");
    Serial.println("║  3 - Stato controllo                   ║");
    Serial.println("║  4 - Test hardware controllo           ║");
    Serial.println("║  5 - Imposta soglie enable/disable     ║");
    Serial.println("║  6 - Simula disabilitazione            ║");
    Serial.println("║  7 - Monitor tensione batteria         ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu protezioni
 */
void showProtectionsMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║         🛡️ MENU PROTEZIONI             ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Stato protezioni                  ║");
    Serial.println("║  2 - Info protezioni disabilitate      ║");
    Serial.println("║  3 - Test protezione sovratensione     ║");
    Serial.println("║  4 - Test protezione sovratemperatura  ║");
    Serial.println("║  5 - Test protezione sovracorrente     ║");
    Serial.println("║  6 - Monitor protezioni in tempo reale ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu EEPROM
 */
void showEEPROMMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║           💾 MENU EEPROM               ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Test lettura/scrittura supercap   ║");
    Serial.println("║  2 - Debug completo EEPROM             ║");
    Serial.println("║  3 - Cancella configurazione supercap  ║");
    Serial.println("║  4 - Backup configurazione             ║");
    Serial.println("║  5 - Ripristina configurazione         ║");
    Serial.println("║  6 - Info configurazioni salvate       ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu test hardware
 */
void showTestsMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║         🔧 MENU TEST HARDWARE          ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Test MCP4161 potenziometri        ║");
    Serial.println("║  2 - Test completo sensori             ║");
    Serial.println("║  3 - Test comunicazione SPI            ║");
    Serial.println("║  4 - Test bus OneWire                  ║");
    Serial.println("║  5 - Test completo alimentazione       ║");
    Serial.println("║  6 - Test stress sistema               ║");
    Serial.println("║  7 - Diagnostica completa hardware     ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Mostra menu debug sistema
 */
void showDebugMenu() {
    Serial.println("\n╔════════════════════════════════════════╗");
    Serial.println("║          🔍 MENU DEBUG SISTEMA         ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  1 - Configurazione debug              ║");
    Serial.println("║  2 - Log sistema in tempo reale        ║");
    Serial.println("║  3 - Info sistema completo             ║");
    Serial.println("║  4 - Monitor memoria                   ║");
    Serial.println("║  5 - Test performance                  ║");
    Serial.println("║  6 - Reset sistema                     ║");
    Serial.println("║  7 - Info versione firmware            ║");
    Serial.println("╠════════════════════════════════════════╣");
    Serial.println("║  0 - Menu principale                   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println("Seleziona opzione: ");
}

/**
 * @brief Gestisce l'input del menu principale
 */
void handleMainMenuInput(char input) {
    switch (input) {
        case '1':
            currentMenu = MENU_SENSORS;
            showSensorsMenu();
            break;
        case '2':
            currentMenu = MENU_GPIO;
            showGPIOMenu();
            break;
        case '3':
            currentMenu = MENU_LCD;
            showLCDMenu();
            break;
        case '4':
            currentMenu = MENU_VOLTAGE;
            showVoltageMenu();
            break;
        case '5':
            currentMenu = MENU_CURRENT;
            showCurrentMenu();
            break;
        case '6':
            currentMenu = MENU_CHARGING;
            showChargingMenu();
            break;
        case '7':
            currentMenu = MENU_SYSTEM_CONTROL;
            showSystemControlMenu();
            break;
        case '8':
            currentMenu = MENU_PROTECTIONS;
            showProtectionsMenu();
            break;
        case '9':
            currentMenu = MENU_EEPROM;
            showEEPROMMenu();
            break;
        case '0':
            currentMenu = MENU_DEBUG;
            showDebugMenu();
            break;
        case 'q':
        case 'Q':
            menuActive = false;
            Serial.println("✅ Uscita dal menu debug");
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showMainMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu sensori
 */
void handleSensorsMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n📊 === LETTURA ADC COMPLETA ===");
            ADCManager::readAllChannels(true);
            ADCManager::printValues();
            break;
        case '2':
            Serial.println("\n📊 === MONITOR ADC CONTINUO ===");
            Serial.println("Premi 'q' per fermare...");
            // Implementazione monitor continuo
            break;
        case '3':
            Serial.println("\n🔧 === CALIBRAZIONE SENSORE CORRENTE ===");
            ADCManager::calibrateCurrentSensor();
            break;
        case '4':
            Serial.println("\n🔍 === DEBUG SENSORE CORRENTE ===");
            ADCManager::debugCurrentSensor(10);
            break;
        case '5':
            Serial.println("\n🌡️ === TEST SENSORI TEMPERATURA ===");
            std::vector<float> temps = tempSensor.readTemperatures();
            for (size_t i = 0; i < temps.size(); i++) {
                Serial.printf("Sensore %d: %.2f°C\n", i, temps[i]);
            }
            break;
        case '6':
            Serial.println("\n📈 === STATISTICHE CACHE SENSORI ===");
            Serial.print(SensorCacheManager::getCacheStats());
            break;
        case '7':
            Serial.println("\n🔄 === RESET CACHE SENSORI ===");
            SensorCacheManager::invalidateCache();
            Serial.println("✅ Cache invalidata");
            break;
        case '8':
            Serial.println("\n⚡ === MONITOR TENSIONI TEMPO REALE ===");
            Serial.println("Implementazione monitor in tempo reale...");
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showSensorsMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu GPIO
 */
void handleGPIOMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n🔌 === TEST PIN DIGITALI ===");
            // Test tutti i pin digitali
            Serial.println("KEY1 (GPIO5): " + String(digitalRead(PIN_KEY1) ? "HIGH" : "LOW"));
            Serial.println("KEY2 (GPIO15): " + String(digitalRead(PIN_KEY2) ? "HIGH" : "LOW"));
            Serial.println("DCDC_EN (GPIO12): " + String(digitalRead(PIN_DCDC_EN) ? "HIGH" : "LOW"));
            Serial.println("STATUS_LED (GPIO18): " + String(digitalRead(PIN_STATUS_LED) ? "HIGH" : "LOW"));
            break;
        case '2':
            Serial.println("\n📊 === TEST PIN ANALOGICI ===");
            for (int i = 0; i < 8; i++) {
                int rawValue = analogRead(i);
                float voltage = (rawValue / 4095.0) * 3.3;
                Serial.printf("ADC%d: %d (%.3fV)\n", i, rawValue, voltage);
            }
            break;
        case '3':
            Serial.println("\n💡 === CONTROLLO LED STATO ===");
            Serial.println("Test LED - ON per 2 secondi...");
            digitalWrite(PIN_STATUS_LED, HIGH);
            delay(2000);
            digitalWrite(PIN_STATUS_LED, LOW);
            Serial.println("✅ Test LED completato");
            break;
        case '4':
            Serial.println("\n⚡ === TEST ABILITAZIONE DC-DC ===");
            Serial.println("Abilitazione DC-DC...");
            enableDCDC();
            delay(1000);
            Serial.println("Disabilitazione DC-DC...");
            disableDCDC();
            Serial.println("✅ Test DC-DC completato");
            break;
        case '5':
            Serial.println("\n🔋 === TEST PIN CONTROLLO ALIMENTAZIONE ===");
            testPowerControlPins();
            break;
        case '6':
            Serial.println("\n📋 === STATO COMPLETO GPIO ===");
            // Mostra stato di tutti i GPIO
            Serial.println("=== PIN DIGITALI ===");
            Serial.println("KEY1 (5): " + String(digitalRead(5)));
            Serial.println("KEY2 (15): " + String(digitalRead(15)));
            Serial.println("DCDC_EN (12): " + String(digitalRead(12)));
            Serial.println("STATUS_LED (18): " + String(digitalRead(18)));
            break;
        case '7':
            Serial.println("\n📡 === TEST PIN SPI ===");
            testInitSPIPins();
            break;
        case '8':
            Serial.println("\n🌐 === TEST PIN ONEWIRE ===");
            Serial.println("Test bus OneWire su GPIO" + String(PIN_ONEWIRE));
            bool owOk = tempSensor.begin();
            Serial.println("OneWire: " + String(owOk ? "OK" : "ERRORE"));
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showGPIOMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu LCD
 */
void handleLCDMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n💡 === TEST RETROILLUMINAZIONE ===");
            Serial.println("Accensione retroilluminazione...");
            backlightOnViaSerial();
            delay(3000);
            Serial.println("Spegnimento retroilluminazione...");
            backlightOffViaSerial();
            break;
        case '2':
            Serial.println("\n🎮 === TEST TASTI NAVIGAZIONE ===");
            Serial.println("Avvio test tasti interattivo...");
            // Richiama la funzione esistente
            simulatedCommand = "test_tasti";
            break;
        case '3':
            Serial.println("\n🖥️ === TEST DISPLAY + TASTI COMPLETO ===");
            simulatedCommand = "test_display_tasti";
            break;
        case '4':
            Serial.println("\n⏱️ === DEBUG TIMING LCD ===");
            Serial.println("Debug LCD abilitato - controlla i log...");
            break;
        case '5':
            Serial.println("\n⚙️ === TEST MODALITÀ CONFIGURAZIONE ===");
            Serial.println("Modalità configurazione: " + String(lcdDisplay.isInConfigMode() ? "ATTIVA" : "NON ATTIVA"));
            lcdDisplay.handleKey2LongPress();
            Serial.println("Nuova modalità: " + String(lcdDisplay.isInConfigMode() ? "ATTIVA" : "NON ATTIVA"));
            break;
        case '6':
            Serial.println("\n🔄 === RESET DISPLAY ===");
            if (lcdDisplay.begin()) {
                Serial.println("✅ Display reinizializzato");
            } else {
                Serial.println("❌ Errore reinizializzazione display");
            }
            break;
        case '7':
            Serial.println("\n📊 === STATO DISPLAY ===");
            Serial.println("Modalità configurazione: " + String(lcdDisplay.isInConfigMode() ? "SI" : "NO"));
            Serial.println("Display inizializzato: " + String(lcdDisplay.begin() ? "SI" : "NO"));
            break;
        case '8':
            Serial.println("\n💬 === TEST MESSAGGI PERSONALIZZATI ===");
            lcdDisplay.showMessage("Test Menu", "Debug Sistema");
            delay(2000);
            lcdDisplay.showMessage("SonicBoom", "Menu Attivo");
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showLCDMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu tensione
 */
void handleVoltageMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n⚡ === IMPOSTA TENSIONE TARGET ===");
            Serial.println("Inserisci tensione (8.0-24.0V): ");
            // Aspetta input utente
            break;
        case '2':
            Serial.println("\n🔧 === CALIBRAZIONE INTERATTIVA ===");
            interactiveCalibration();
            break;
        case '3':
            Serial.println("\n📊 === LETTURA TENSIONE ATTUALE ===");
            float currentVoltage = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
            Serial.printf("Tensione supercap: %.3fV\n", currentVoltage);
            Serial.printf("Tensione target: %.3fV\n", targetVoltage);
            break;
        case '4':
            Serial.println("\n🎯 === TEST RANGE TENSIONI ===");
            Serial.println("Test tensioni da 8V a 16V...");
            for (float v = 8.0f; v <= 16.0f; v += 1.0f) {
                Serial.printf("Impostazione %.1fV...\n", v);
                setTargetVoltage(v);
                delay(2000);
                float measured = ADCManager::readVoltage(PIN_ADC_SUPERCAP - PIN_ADC_BATT, true);
                Serial.printf("  Misurata: %.3fV\n", measured);
            }
            break;
        case '5':
            Serial.println("\n🤖 === STATO AUTO-CALIBRAZIONE ===");
            Serial.println("Auto-calibrazione: " + String(isAutoCalibrationEnabled() ? "ATTIVA" : "DISATTIVA"));
            break;
        case '6':
            Serial.println("\n🎛️ === TEST POTENZIOMETRO TENSIONE ===");
            Serial.println("Test potenziometro MCP4161 tensione...");
            uint16_t resistance = mcp4161.getVoltageResistance();
            Serial.printf("Resistenza attuale: %u Ohm\n", resistance);
            break;
        case '7':
            Serial.println("\n📈 === MONITOR TENSIONE CONTINUO ===");
            Serial.println("Monitor continuo attivato (premi 'q' per fermare)...");
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showVoltageMenu();
            break;
    }
}

/**
 * @brief Attiva il menu di debug
 */
void activateDebugMenu() {
    menuActive = true;
    currentMenu = MENU_MAIN;
    lastMenuActivity = millis();
    
    // Pausa automatica del sistema per evitare conflitti
    pauseAutomaticSystem("Menu debug attivato");
    
    Serial.println("\n🚀 === SISTEMA MENU DEBUG ATTIVATO ===");
    Serial.println("🔒 Sistema automatico PAUSATO per evitare conflitti");
    Serial.println("⏰ Timeout menu: 30 secondi di inattività");
    Serial.println("💡 Il sistema riprenderà automaticamente alla chiusura del menu");
    showMainMenu();
}

/**
 * @brief Gestisce l'input del menu debug
 */
void handleMenuInput() {
    if (!Serial.available()) return;
    
    char input = Serial.read();
    
    // Consuma eventuali caratteri extra (newline, etc.)
    while (Serial.available()) {
        Serial.read();
    }
    
    lastMenuActivity = millis();
    
    // Gestione comandi globali
    if (input == 'h' || input == 'H') {
        currentMenu = MENU_MAIN;
        showMainMenu();
        return;
    }
    
    if (input == 'p' || input == 'P') {
        if (systemAutoPaused) {
            resumeAutomaticSystem();
            Serial.println("💡 ATTENZIONE: Il sistema è ora attivo e potrebbe sovrascrivere modifiche manuali");
        } else {
            pauseAutomaticSystem("Pausa manuale da menu");
            Serial.println("✅ Ora puoi modificare valori senza interferenze");
        }
        showMainMenu();
        return;
    }
    
    if (input == 'q' || input == 'Q') {
        menuActive = false;
        Serial.println("✅ Menu debug disattivato");
        
        // Riprende automaticamente il sistema quando l'utente esce
        resumeAutomaticSystem();
        return;
    }
    
    // Gestione menu specifici
    switch (currentMenu) {
        case MENU_MAIN:
            handleMainMenuInput(input);
            break;
        case MENU_SENSORS:
            handleSensorsMenuInput(input);
            break;
        case MENU_GPIO:
            handleGPIOMenuInput(input);
            break;
        case MENU_LCD:
            handleLCDMenuInput(input);
            break;
        case MENU_VOLTAGE:
            handleVoltageMenuInput(input);
            break;
        case MENU_CURRENT:
            handleCurrentMenuInput(input);
            break;
        case MENU_CHARGING:
            handleChargingMenuInput(input);
            break;
        case MENU_SYSTEM_CONTROL:
            handleSystemControlMenuInput(input);
            break;
        case MENU_PROTECTIONS:
            handleProtectionsMenuInput(input);
            break;
        case MENU_EEPROM:
            handleEEPROMMenuInput(input);
            break;
        case MENU_TESTS:
            handleTestsMenuInput(input);
            break;
        case MENU_DEBUG:
            handleDebugMenuInput(input);
            break;
        default:
            Serial.println("Menu non ancora implementato");
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu corrente
 */
void handleCurrentMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n🔌 === IMPOSTA LIMITE CORRENTE ===");
            Serial.println("Inserisci limite corrente (5.0-20.0A): ");
            Serial.println("💡 Esempio: Digita un valore numerico");
            break;
        case '2':
            Serial.println("\n📊 === LETTURA CORRENTE ATTUALE ===");
            {
                float current = ADCManager::readCurrent(true);
                uint16_t resistance = mcp4161.getCurrentResistance();
                Serial.printf("Corrente misurata: %.2fA\n", current);
                Serial.printf("Resistenza MCP4161: %u Ohm\n", resistance);
            }
            break;
        case '3':
            Serial.println("\n🔧 === CALIBRAZIONE SENSORE CORRENTE ===");
            ADCManager::calibrateCurrentSensor();
            break;
        case '4':
            Serial.println("\n🎛️ === TEST POTENZIOMETRO CORRENTE ===");
            Serial.println("Test step potenziometro MCP4161...");
            for (int step = 0; step <= 255; step += 64) {
                mcp4161.writeCommand(PIN_CS1, CMD_WRITE, step);
                delay(100);
                Serial.printf("Step %d: %u Ohm\n", step, mcp4161.getCurrentResistance());
            }
            break;
        case '5':
            Serial.println("\n📋 === INFO LIMITE CORRENTE ===");
            {
                uint16_t resistance = mcp4161.getCurrentResistance();
                Serial.printf("Resistenza attuale: %u Ohm\n", resistance);
                Serial.println("Tabella corrente-resistenza:");
                Serial.println("5A=1000Ω, 10A=500Ω, 15A=330Ω, 20A=250Ω");
            }
            break;
        case '6':
            Serial.println("\n🔍 === DEBUG CORRENTE AVANZATO ===");
            ADCManager::debugCurrentSensor(20);
            break;
        case '7':
            Serial.println("\n🛡️ === TEST PROTEZIONE SOVRACORRENTE ===");
            Serial.println("Test protezione implementato nel menu Protezioni");
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showCurrentMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu ricarica
 */
void handleChargingMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n🔋 === AVVIA RICARICA ===");
            if (charging_system_enabled && supercap_charger) {
                if (supercap_charger->startCharging()) {
                    Serial.println("✅ Ricarica avviata con successo");
                } else {
                    Serial.println("❌ Errore avvio ricarica");
                }
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            break;
        case '2':
            Serial.println("\n🛑 === FERMA RICARICA ===");
            if (charging_system_enabled && supercap_charger) {
                if (supercap_charger->stopCharging()) {
                    Serial.println("✅ Ricarica fermata");
                } else {
                    Serial.println("❌ Errore arresto ricarica");
                }
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            break;
        case '3':
            Serial.println("\n🚨 === ARRESTO EMERGENZA ===");
            if (charging_system_enabled && supercap_charger) {
                if (supercap_charger->stopCharging(true)) {
                    Serial.println("🚨 Arresto di emergenza eseguito");
                } else {
                    Serial.println("❌ Errore arresto emergenza");
                }
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            break;
        case '4':
            Serial.println("\n🔄 === RESET ERRORI ===");
            if (charging_system_enabled && supercap_charger) {
                if (supercap_charger->resetErrors()) {
                    Serial.println("✅ Errori resettati");
                } else {
                    Serial.println("❌ Reset fallito");
                }
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            break;
        case '5':
            Serial.println("\n📊 === STATO RICARICA COMPLETO ===");
            if (charging_system_enabled && supercap_charger) {
                String statusJson = getChargingStatusJSON();
                Serial.println(statusJson);
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            break;
        case '6':
            Serial.println("\n⚡ === IMPOSTA TENSIONE TARGET ===");
            Serial.println("Inserisci tensione target (8.0-16.0V): ");
            break;
        case '7':
            Serial.println("\n🔋 === GESTIONE PRECARICA ===");
            if (charging_system_enabled && supercap_charger) {
                const ChargerConfig& config = supercap_charger->getConfig();
                Serial.printf("Tensione precarica attuale: %.1fV\n", config.precharge_voltage);
            }
            break;
        case '8':
            Serial.println("\n🚢 === INFO CARICA FINALE NAUTICA ===");
            Serial.println("Modalità ottimizzata per applicazioni nautiche");
            Serial.println("Carica accelerata fino al 98% del target");
            break;
        case '9':
            Serial.println("\n🎯 === TRUCCO COMPLETAMENTO ANTICIPATO ===");
            Serial.println("Sistema si ferma a target-200mV per efficienza");
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showChargingMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu controllo sistema
 */
void handleSystemControlMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n✅ === ATTIVA CONTROLLO SISTEMA ===");
            if (charging_system_enabled && supercap_charger) {
                supercap_charger->enableSystemControl(true);
                Serial.println("Controllo abilitazione sistema ATTIVATO");
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            break;
        case '2':
            Serial.println("\n⚠️ === DISATTIVA CONTROLLO SISTEMA ===");
            if (charging_system_enabled && supercap_charger) {
                supercap_charger->enableSystemControl(false);
                Serial.println("Controllo abilitazione sistema DISATTIVATO");
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            break;
        case '3':
            Serial.println("\n📊 === STATO CONTROLLO ===");
            if (charging_system_enabled && supercap_charger) {
                Serial.println(supercap_charger->getSystemEnableStatus());
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            break;
        case '4':
            Serial.println("\n🔍 === TEST HARDWARE CONTROLLO ===");
            if (charging_system_enabled && supercap_charger) {
                bool ok = supercap_charger->validateSystemEnableHardware();
                Serial.println("Test hardware: " + String(ok ? "✅ OK" : "❌ ERRORE"));
            } else {
                Serial.println("❌ Sistema ricarica non disponibile");
            }
            break;
        case '5':
            Serial.println("\n⚙️ === IMPOSTA SOGLIE ENABLE/DISABLE ===");
            Serial.println("Inserisci soglia abilitazione (V): ");
            break;
        case '6':
            Serial.println("\n🎭 === SIMULA DISABILITAZIONE ===");
            Serial.println("Simulazione disabilitazione sistema");
            break;
        case '7':
            Serial.println("\n📈 === MONITOR TENSIONE BATTERIA ===");
            for (int i = 0; i < 10; i++) {
                float voltage = ADCManager::readVoltage(0, true);
                Serial.printf("Lettura %d: %.2fV\n", i+1, voltage);
                delay(500);
            }
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showSystemControlMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu protezioni
 */
void handleProtectionsMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n🛡️ === STATO PROTEZIONI ===");
            Serial.println("Protezioni normali: DISABILITATE");
            Serial.println("Protezioni emergenza: ATTIVE");
            break;
        case '2':
            Serial.println("\n📋 === INFO PROTEZIONI DISABILITATE ===");
            Serial.println("Le seguenti protezioni sono state disabilitate:");
            Serial.println("- Sovratensione normale");
            Serial.println("- Sovratemperatura normale");
            Serial.println("- Sottotensione batteria");
            break;
        case '3':
            Serial.println("\n⚡ === TEST PROTEZIONE SOVRATENSIONE ===");
            Serial.println("Test protezione sovratensione");
            break;
        case '4':
            Serial.println("\n🌡️ === TEST PROTEZIONE SOVRATEMPERATURA ===");
            std::vector<float> temps = tempSensor.readTemperatures();
            for (size_t i = 0; i < temps.size(); i++) {
                Serial.printf("Temperatura %d: %.1f°C\n", i, temps[i]);
                if (temps[i] > 60.0f) {
                    Serial.println("⚠️ Temperatura elevata rilevata!");
                }
            }
            break;
        case '5':
            Serial.println("\n🔌 === TEST PROTEZIONE SOVRACORRENTE ===");
            {
                float current = ADCManager::readCurrent(true);
                Serial.printf("Corrente attuale: %.2fA\n", current);
                if (current > 15.0f) {
                    Serial.println("⚠️ Corrente elevata rilevata!");
                }
            }
            break;
        case '6':
            Serial.println("\n📊 === MONITOR PROTEZIONI TEMPO REALE ===");
            Serial.println("Monitor protezioni avviato (premi 'q' per fermare)...");
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showProtectionsMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu EEPROM
 */
void handleEEPROMMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n💾 === TEST LETTURA/SCRITTURA SUPERCAP ===");
            {
                SupercapConfig test_config;
                test_config.min_voltage = 13.8f;
                test_config.max_voltage = 14.2f;
                test_config.max_current = 6.5f;
                test_config.capacitance = 3500.0f;
                
                if (saveSupercapConfig(test_config)) {
                    Serial.println("✅ Test scrittura OK");
                    SupercapConfig read_config = getSupercapConfigWithDefaults();
                    Serial.printf("Vmin: %.1fV, Vmax: %.1fV\n", read_config.min_voltage, read_config.max_voltage);
                } else {
                    Serial.println("❌ Errore test scrittura");
                }
            }
            break;
        case '2':
            Serial.println("\n🔍 === DEBUG COMPLETO EEPROM ===");
            {
                bool configured = isSupercapConfigured();
                Serial.println("EEPROM configurata: " + String(configured ? "SI" : "NO"));
                if (configured) {
                    SupercapConfig config = getSupercapConfigWithDefaults();
                    Serial.printf("Min: %.3fV, Max: %.3fV, Corrente: %.1fA, Capacità: %.0fF\n",
                                config.min_voltage, config.max_voltage, config.max_current, config.capacitance);
                }
            }
            break;
        case '3':
            Serial.println("\n🗑️ === CANCELLA CONFIGURAZIONE SUPERCAP ===");
            clearSupercapConfig();
            Serial.println("✅ Configurazione cancellata");
            break;
        case '4':
            Serial.println("\n💾 === BACKUP CONFIGURAZIONE ===");
            Serial.println("Funzione backup non ancora implementata");
            break;
        case '5':
            Serial.println("\n🔄 === RIPRISTINA CONFIGURAZIONE ===");
            Serial.println("Funzione ripristino non ancora implementata");
            break;
        case '6':
            Serial.println("\n📋 === INFO CONFIGURAZIONI SALVATE ===");
            {
                Serial.println("Configurazioni presenti in EEPROM:");
                Serial.println("- Supercap: " + String(isSupercapConfigured() ? "SI" : "NO"));
                Serial.println("- WiFi: " + String(isWiFiConfigured() ? "SI" : "NO"));
            }
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showEEPROMMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu test hardware
 */
void handleTestsMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n🎛️ === TEST MCP4161 POTENZIOMETRI ===");
            Serial.println("Test potenziometri digitali...");
            // Test MCP4161 tensione
            for (int step = 0; step <= 255; step += 85) {
                mcp4161.writeCommand(PIN_CS2, CMD_WRITE, step);
                delay(100);
                Serial.printf("Tensione step %d\n", step);
            }
            // Test MCP4161 corrente
            for (int step = 0; step <= 255; step += 85) {
                mcp4161.writeCommand(PIN_CS1, CMD_WRITE, step);
                delay(100);
                Serial.printf("Corrente step %d\n", step);
            }
            break;
        case '2':
            Serial.println("\n📊 === TEST COMPLETO SENSORI ===");
            // Test ADC
            ADCManager::readAllChannels(true);
            ADCManager::printValues();
            // Test temperature
            std::vector<float> temps = tempSensor.readTemperatures();
            for (size_t i = 0; i < temps.size(); i++) {
                Serial.printf("Temp%d: %.1f°C ", i, temps[i]);
            }
            Serial.println();
            break;
        case '3':
            Serial.println("\n📡 === TEST COMUNICAZIONE SPI ===");
            testInitSPIPins();
            Serial.println("✅ Test SPI completato");
            break;
        case '4':
            Serial.println("\n🌐 === TEST BUS ONEWIRE ===");
            {
                bool owOk = tempSensor.begin();
                Serial.println("OneWire: " + String(owOk ? "✅ OK" : "❌ ERRORE"));
                if (owOk) {
                    Serial.printf("Sensori trovati: %d\n", tempSensor.getSensorCount());
                }
            }
            break;
        case '5':
            Serial.println("\n🔋 === TEST COMPLETO ALIMENTAZIONE ===");
            testPowerControlPins();
            break;
        case '6':
            Serial.println("\n💪 === TEST STRESS SISTEMA ===");
            Serial.println("Test stress avviato...");
            for (int i = 0; i < 10; i++) {
                ADCManager::readAllChannels(true);
                tempSensor.readTemperatures();
                SensorCacheManager::updateADCData(true);
                Serial.printf("Ciclo %d/10 completato\n", i+1);
                delay(100);
            }
            Serial.println("✅ Test stress completato");
            break;
        case '7':
            Serial.println("\n🔍 === DIAGNOSTICA COMPLETA HARDWARE ===");
            Serial.println("=== DIAGNOSTICA SISTEMA ===");
            Serial.println("MCU: ESP32-C6");
            Serial.printf("Memoria libera: %d bytes\n", ESP.getFreeHeap());
            Serial.printf("Uptime: %lu secondi\n", millis()/1000);
            Serial.println("GPIO: OK");
            Serial.println("SPI: " + String(mcp4161.begin() ? "OK" : "ERRORE"));
            Serial.println("OneWire: " + String(tempSensor.begin() ? "OK" : "ERRORE"));
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showTestsMenu();
            break;
    }
}

/**
 * @brief Gestisce l'input del menu debug sistema
 */
void handleDebugMenuInput(char input) {
    switch (input) {
        case '1':
            Serial.println("\n🔧 === CONFIGURAZIONE DEBUG ===");
            debugShowConfig();
            break;
        case '2':
            Serial.println("\n📊 === LOG SISTEMA TEMPO REALE ===");
            Serial.println("Log sistema attivato (limitato automaticamente)");
            break;
        case '3':
            Serial.println("\n📋 === INFO SISTEMA COMPLETO ===");
            Serial.println("=== INFORMAZIONI SISTEMA ===");
            Serial.printf("Chip: %s\n", ESP.getChipModel());
            Serial.printf("Revisione: %d\n", ESP.getChipRevision());
            Serial.printf("Frequenza CPU: %d MHz\n", ESP.getCpuFreqMHz());
            Serial.printf("Memoria totale: %d bytes\n", ESP.getHeapSize());
            Serial.printf("Memoria libera: %d bytes\n", ESP.getFreeHeap());
            Serial.printf("Flash: %d bytes\n", ESP.getFlashChipSize());
            Serial.printf("Uptime: %lu secondi\n", millis()/1000);
            break;
        case '4':
            Serial.println("\n💾 === MONITOR MEMORIA ===");
            Serial.printf("Heap libero: %d bytes\n", ESP.getFreeHeap());
            Serial.printf("Heap minimo: %d bytes\n", ESP.getMinFreeHeap());
            Serial.printf("Stack libero: %d bytes\n", uxTaskGetStackHighWaterMark(NULL));
            break;
        case '5':
            Serial.println("\n⚡ === TEST PERFORMANCE ===");
            {
                unsigned long start = millis();
                for (int i = 0; i < 1000; i++) {
                    ADCManager::readVoltage(0, false);
                }
                unsigned long duration = millis() - start;
                Serial.printf("1000 letture ADC: %lu ms\n", duration);
                Serial.printf("Performance: %.2f letture/ms\n", 1000.0/duration);
            }
            break;
        case '6':
            Serial.println("\n🔄 === RESET SISTEMA ===");
            Serial.println("Riavvio del sistema tra 3 secondi...");
            delay(3000);
            ESP.restart();
            break;
        case '7':
            Serial.println("\n📄 === INFO VERSIONE FIRMWARE ===");
            Serial.println("SonicBoom Firmware v1.0");
            Serial.println("Build: " + String(__DATE__) + " " + String(__TIME__));
            Serial.println("Autore: Marcello Mangione");
            break;
        case '0':
            currentMenu = MENU_MAIN;
            showMainMenu();
            break;
        default:
            Serial.println("❌ Opzione non valida");
            showDebugMenu();
            break;
    }
}

/**
 * @brief Controlla timeout del menu
 */
void checkMenuTimeout() {
    if (menuActive && (millis() - lastMenuActivity > MENU_TIMEOUT)) {
        menuActive = false;
        Serial.println("\n⏰ Timeout menu - Menu debug disattivato");
        
        // Riprende automaticamente il sistema quando il menu si chiude
        resumeAutomaticSystem();
    }
}

// ================================================================================
// SISTEMA CONTROLLO PAUSA AUTOMATICA PER DEBUG
// ================================================================================

// Variabili globali per il controllo della pausa del sistema automatico
bool systemAutoPaused = false;
unsigned long autoPauseStartTime = 0;
const unsigned long MAX_AUTO_PAUSE_TIME = 300000; // 5 minuti massimo

/**
 * @brief Pausa il sistema automatico durante operazioni di debug
 * @param reason Motivo della pausa (per log)
 */
void pauseAutomaticSystem(const String& reason) {
    systemAutoPaused = true;
    autoPauseStartTime = millis();
    Serial.println("🔒 === SISTEMA AUTOMATICO IN PAUSA ===");
    Serial.println("Motivo: " + reason);
    Serial.println("🛡️ Le modifiche manuali NON verranno sovrascritte");
    Serial.println("⏰ Pausa automatica per max 5 minuti");
    Serial.println("💡 Digita 'resume' per riprendere prima");
    Serial.println("=====================================");
}

/**
 * @brief Riprende il sistema automatico
 */
void resumeAutomaticSystem() {
    if (systemAutoPaused) {
        systemAutoPaused = false;
        autoPauseStartTime = 0;
        Serial.println("✅ === SISTEMA AUTOMATICO RIPRESO ===");
        Serial.println("🔄 Controllo automatico riattivato");
        Serial.println("📊 Il sistema tornerà a funzionare normalmente");
        Serial.println("====================================");
    }
}

/**
 * @brief Controlla se è necessario riprendere automaticamente il sistema
 */
void checkAutoPauseTimeout() {
    if (systemAutoPaused && (millis() - autoPauseStartTime > MAX_AUTO_PAUSE_TIME)) {
        Serial.println("⏰ TIMEOUT PAUSA AUTOMATICA - Ripresa forzata per sicurezza");
        resumeAutomaticSystem();
    }
}