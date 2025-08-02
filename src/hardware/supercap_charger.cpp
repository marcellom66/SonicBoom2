/**
 * @file supercap_charger.cpp
 * @brief Implementazione Sistema di Ricarica Intelligente Rapida per Supercondensatori
 * @author Marcello Mangione
 * @date 2024
 * 
 * @details Implementazione completa del sistema di ricarica ottimizzata con:
 * - Pre-carica minima da batteria (0-precharge_voltage in 60-90 minuti)
 * - Carica DC/DC progressiva (precharge_voltage-target in 1-2 ore) 
 * - Controllo tensione intelligente senza PWM
 * - Protezioni multi-livello con recovery automatico
 * - Efficienza massimizzata e monitoring continuo
 * 
 * @section architecture Architettura del Sistema
 * Il sistema implementa una macchina a stati finiti con i seguenti stati principali:
 * - CHARGER_STANDBY: Sistema in attesa, pronto per l'avvio
 * - CHARGER_PRE_CHARGING_MIN: Pre-carica da batteria fino a precharge_voltage supercap
 * - CHARGER_CHARGING_DC_PROGRESSIVE: Carica DC/DC progressiva da precharge_voltage a tensione target
 * - CHARGER_CHARGING_SOLAR: Mantenimento tramite pannello solare
 * - CHARGER_MAINTAINING: Mantenimento tensione target raggiunta
 * - CHARGER_ERROR: Stato di errore con protezioni attive
 * 
 * @section safety Sistemi di Sicurezza
 * - Controllo sovracorrente (>15A = emergenza immediata)
 * - Controllo sovratensione (>16V = limite hardware assoluto) 
 * - Controllo sovratemperatura (>70°C = arresto sicurezza)
 * - Watchdog anti-loop per prevenire stati inconsistenti
 * - Recovery automatico da condizioni di errore
 * 
 * @section performance Ottimizzazioni Prestazioni
 * - Algoritmo adattivo per corrente di carica progressiva
 * - Controllo efficienza DC/DC con feedback in tempo reale
 * - Diagnostica automatica per distinguere carichi reali da elettronici
 * - Gestione intelligente delle fonti di alimentazione
 * 
 * @note Questo file segue le convenzioni hardware specifiche per ESP32-C6 
 *       con particolare attenzione alla gestione energetica e alle limitazioni 
 *       di memoria dei sistemi embedded.
 * 
 * @warning Le modifiche a questo sistema devono essere testate approfonditamente
 *          su hardware reale data la natura critica dei controlli di sicurezza.
 */

#include "supercap_charger.h"
#include "../utils/debug_utils.h"
#include "../storage/storage_manager.h"
#include "adc_manager.h"
#include "../core/sensor_cache.h"

// ================================================================================
// CONFIGURAZIONE DEBUG E LOGGING
// ================================================================================

/**
 * @brief Variabile globale per controllo debug verboso
 * @details Controlla il livello di logging dettagliato per debugging e 
 *          analisi sistemica. Impostare a false in produzione per ottimizzare
 *          le prestazioni e ridurre l'utilizzo della memoria.
 * @note Modificare questa variabile per abilitare/disabilitare i log verbosi
 */
bool SUPERCAP_VERBOSE_DEBUG = false; // 🔧 DISABILITATO per ridurre timeout

/**
 * @brief Macro per logging condizionale verboso
 * @param message Messaggio da loggare se il debug verboso è abilitato
 * @details Utilizza la variabile globale SUPERCAP_VERBOSE_DEBUG per 
 *          controllare se emettere o meno i messaggi di debug dettagliati
 */
#define VERBOSE_LOG(message) if (SUPERCAP_VERBOSE_DEBUG) { debugLog("[VERBOSE] " + String(message)); }

/**
 * @brief Macro per logging formattato condizionale 
 * @param format Formato del messaggio (compatibile con String formatting)
 * @param ... Argomenti variabili per il formato
 * @details Versione formattata della macro VERBOSE_LOG per messaggi complessi
 */
#define VERBOSE_LOG_FORMAT(format, ...) if (SUPERCAP_VERBOSE_DEBUG) { debugLog("[VERBOSE] " + String(format)); }

// ================================================================================
// COSTRUTTORE E DISTRUTTORE
// ================================================================================

/**
 * @brief Costruttore della classe SupercapCharger
 * @details Inizializza tutti i membri della classe ai valori di default sicuri.
 *          Imposta lo stato iniziale del sistema e prepara le strutture dati
 *          per il corretto funzionamento del sistema di ricarica.
 * 
 * @section init_sequence Sequenza di Inizializzazione:
 * 1. Configurazione di default con valori sicuri
 * 2. Stato iniziale CHARGER_STANDBY 
 * 3. Nessuna fonte attiva (SOURCE_NONE)
 * 4. Flag di isteresi per controllo Vmin/Vmax
 * 5. Watchdog anti-loop per prevenire stati bloccati
 * 6. Variabili di timing per controlli periodici
 * 
 * @note Il costruttore non esegue inizializzazioni hardware - questo avviene
 *       nella funzione begin() per permettere gestione degli errori
 */
SupercapCharger::SupercapCharger() {
    // Inizializzazione configurazione di default
    _config = ChargerConfig();
    
    // Inizializzazione stato
    _status = ChargerStatus();
    _status.state = CHARGER_STANDBY;
    _status.active_source = SOURCE_NONE;
    _status.error = ERROR_NONE;
    
    // *** INIZIALIZZAZIONE FLAG ISTERESI VMIN/VMAX ***
    // Questi flag prevengono oscillazioni continue tra stati di carica
    _status.vmax_reached_flag = false;  // All'avvio può caricare
    _status.charging_allowed = true;    // All'avvio può caricare
    
    // Inizializzazione flags
    _initialized = false;
    _charging_active = false;
    _auto_source_selection = true;
    _dcdc_initialized = false;
    _dcdc_enabled = false;
    _protection_active = false;
    
    // Inizializzazione diagnostica
    _diagnostics_enabled = true;
    _last_diagnostic_time = 0;
    _diagnostic_interval = 10000; // 10 secondi
    
    // Inizializzazione variabili diagnostica tensione reale
    _real_supercap_voltage = 0.0f;
    _loaded_supercap_voltage = 0.0f;
    _last_diagnostic_reading = 0;
    _diagnostic_disconnect_time = 100; // 100ms
    _diagnostic_in_progress = false;
    _diagnostic_disconnect_start = 0;
    
    // *** INIZIALIZZAZIONE FLAG CONTROLLO STATO DISABILITATO ***
    _first_disabled_entry_done = false; // Reset all'avvio per permettere primo spegnimento display
    
    // *** INIZIALIZZAZIONE WATCHDOG ANTI-LOOP ***
    // Previene stati infiniti e rileva condizioni di stallo del sistema
    _last_state_change_time = millis();
    _last_voltage_change_time = millis();
    _consecutive_same_decisions = 0;
    _last_decision_voltage = 0.0f;
    _watchdog_reset_count = 0;
    
    // Inizializzazione timing
    _last_adc_read = 0;
    _last_protection_check = 0;
    _last_display_update = 0;
    _last_voltage_adjust = 0;
    
    Serial.println("🛡️ WATCHDOG ANTI-LOOP INIZIALIZZATO");
}

/**
 * @brief Distruttore della classe SupercapCharger
 * @details Esegue arresto di emergenza se il sistema di ricarica è attivo
 *          al momento della distruzione dell'oggetto. Garantisce la sicurezza
 *          del sistema anche in caso di terminazione imprevista del programma.
 * 
 * @warning Questo distruttore esegue operazioni hardware critiche per la sicurezza
 */
SupercapCharger::~SupercapCharger() {
    if (_charging_active) {
        stopCharging(true); // Arresto di emergenza
    }
}

/**
 * @brief Inizializza il sistema di ricarica SupercapCharger
 * @param mcp_manager Puntatore al manager MCP4161 per controllo DC/DC
 * @param config Configurazione personalizzata (opzionale, se NULL usa default)
 * @return true se inizializzazione completata con successo, false altrimenti
 * 
 * @details Questa funzione esegue l'inizializzazione completa del sistema:
 * 1. Validazione parametri di input e collegamento hardware
 * 2. Collegamento al sensore di temperatura globale per sicurezza
 * 3. Caricamento configurazione da EEPROM o applicazione valori default
 * 4. Inizializzazione strutture dati e stato del sistema
 * 5. Diagnostica automatica per rilevamento tipo di carico
 * 6. Test funzionalità critiche e autotest sicurezza
 * 
 * @section diagnostic Diagnostica Automatica
 * La funzione esegue una diagnostica completa per distinguere tra:
 * - Carichi elettronici (resistenza ~10Ω)
 * - Supercondensatori reali (capacità elevata)
 * - Stati di carica parziale vs. completa
 * 
 * @note Questa funzione deve essere chiamata prima di qualsiasi altra
 *       operazione sul sistema di ricarica
 * 
 * @warning Esegue operazioni hardware critiche - non chiamare durante
 *          operazioni di ricarica attive
 */
bool SupercapCharger::begin(MCP4161Manager* mcp_manager, const ChargerConfig* config) {
    VERBOSE_LOG("🔧 BEGIN: Inizio inizializzazione SupercapCharger");
    
    if (!mcp_manager) {
        debugLog("ERRORE: MCP4161Manager non valido");
        VERBOSE_LOG("❌ BEGIN: MCP4161Manager è nullptr");
        return false;
    }
    
    _mcp_manager = mcp_manager;
    VERBOSE_LOG("✅ BEGIN: MCP4161Manager assegnato");
    
    // *** IMPOSTA CALLBACK PER TENSIONE SUPERCAP REALE ***
    // Critico: MCP4161 deve usare tensione reale per controllo gap corretto
    _mcp_manager->setSupercapVoltageCallback([this]() -> float {
        return _status.supercap_voltage;
    });
    VERBOSE_LOG("✅ BEGIN: Callback tensione supercap impostato");
    
    // *** CONFIGURA GAP MASSIMO SICURO BASATO SUL TIPO DI SUPERCAP ***
    // Gap ottimale per supercap 3200F-5000F per limitare correnti a 15A
    _mcp_manager->setMaxSafeGap(3.5f); // Gap più grande per fase intermedia
    _mcp_manager->setMinSupercapVoltageForDCDC(1.6f); // Soglia per strategia a tre fasi
    VERBOSE_LOG("✅ BEGIN: Protezioni gap configurate (3.5V max per fase intermedia, 1.6V min per strategia a 3 fasi)");
    
    // *** COLLEGAMENTO SENSORE TEMPERATURA GLOBALE PER SICUREZZA ANTI-INCENDIO ***
    // Collegamento al sensore temperatura globale per letture reali
    extern TempSensor tempSensor;
    _temp_sensor = &tempSensor;
    VERBOSE_LOG("🔥 BEGIN: Sensore temperatura collegato per sicurezza anti-incendio");
    
    // Applica configurazione personalizzata o usa default
    if (config) {
        _config = *config;
        VERBOSE_LOG("✅ BEGIN: Configurazione personalizzata applicata");
    } else {
        VERBOSE_LOG("ℹ️ BEGIN: Usando configurazione di default");
    }
    
    // *** CARICAMENTO PARAMETRI SUPERCAP DA STORAGE (UNICA FONTE DI CONFIGURAZIONE) ***
    debugLog("📂 BEGIN: Caricamento parametri supercap da memoria EEPROM");
    bool eeprom_loaded = loadSupercapParametersFromStorage();
    
    if (!eeprom_loaded || !isSupercapConfigured()) {
        debugLog("⚙️ BEGIN: Nessuna configurazione EEPROM valida, uso valori di default");
        debugLog("   - Tensione ON (default): " + String(_config.activation_voltage, 2) + "V");
        debugLog("   - Tensione OFF (default): " + String(_config.target_voltage, 2) + "V");
        debugLog("   - Corrente max (default): " + String(_config.max_charge_current, 1) + "A");
    } else {
        debugLog("✅ BEGIN: Configurazione EEPROM caricata correttamente");
        debugLog("   - Tensione ON (da EEPROM): " + String(_config.activation_voltage, 2) + "V");
        debugLog("   - Tensione OFF (da EEPROM): " + String(_config.target_voltage, 2) + "V");
        debugLog("   - Corrente max (da EEPROM): " + String(_config.max_charge_current, 1) + "A");
    }
    
    // Inizializza stato
    _status = {};
    _status.state = CHARGER_STANDBY;
    _status.active_source = SOURCE_NONE;
    _status.error = ERROR_NONE;
    _status.state_start_time = millis();
    
    // Inizializzazione dei nuovi campi per la stima della capacità
    _status.last_estimated_capacity_F = 0.0f;
    _status.capacitance_estimated_this_cycle = false;
    
    VERBOSE_LOG("✅ BEGIN: Status struttura inizializzata");
    
    // Configurazione flags
    _auto_source_selection = true;
    _charging_active = false;
    _initialized = true;
    VERBOSE_LOG("✅ BEGIN: Flags configurati (auto_source=true, charging_active=false, initialized=true)");
    
    // Reset timing
    _last_adc_read = 0;
    _last_protection_check = 0;
    _last_display_update = 0;
    _last_voltage_adjust = 0;
    VERBOSE_LOG("✅ BEGIN: Timing variables resettate");
    
    // *** DIAGNOSTICA FORZATA ALL'AVVIO ***
    // CRITICO: Distinguere tra carico elettronico e supercap reali
    debugLog("🔬 DIAGNOSTICA FORZATA ALL'AVVIO - Rilevamento tipo carico");
    debugLog("   Obiettivo: Distinguere carico elettronico (10Ω) da supercap reali");
    
    // Aspetta stabilizzazione ADC
    delay(100);
    
    // Prima lettura con eventuali correnti residue
    ADCManager::ADCValues adc_initial = ADCManager::readAllChannels(true);
    float voltage_with_residual = adc_initial.voltage[3]; // PIN_ADC_SUPERCAP
    debugLog("📊 LETTURA INIZIALE: " + String(voltage_with_residual, 2) + "V (con eventuali correnti residue)");
    
    // FORZATURA SPEGNIMENTO TOTALE per lettura a vuoto
    debugLog("🔌 SPEGNIMENTO TOTALE: Disattivazione tutte le fonti per 200ms");
    
    // Assicurati che tutto sia spento
    digitalWrite(PIN_ON_DC, LOW);
    digitalWrite(PIN_ON_SOLAR, HIGH);   // HIGH disabilita il pannello solare
    digitalWrite(PIN_ON_BATT, LOW);
    
    // Attesa più lunga per stabilizzazione completa
    delay(200);
    
    // Lettura multipla per precisione
    float voltage_sum = 0.0f;
    const int num_readings = 10;
    
    debugLog("📏 LETTURA A VUOTO: " + String(num_readings) + " campioni per precisione");
    for (int i = 0; i < num_readings; i++) {
        ADCManager::ADCValues adc_values = ADCManager::readAllChannels(true);
        voltage_sum += adc_values.voltage[3];
        delay(20); // Pausa tra letture
    }
    
    float voltage_no_load = voltage_sum / num_readings;
    _real_supercap_voltage = voltage_no_load;
    _loaded_supercap_voltage = voltage_with_residual;
    _last_diagnostic_reading = millis();
    
    debugLog("✅ TENSIONE A VUOTO: " + String(voltage_no_load, 2) + "V (media di " + String(num_readings) + " letture)");
    
    // *** ANALISI TIPO DI CARICO ***
    float voltage_difference = voltage_with_residual - voltage_no_load;
    debugLog("🔍 ANALISI CARICO:");
    debugLog("   - Con residui: " + String(voltage_with_residual, 2) + "V");
    debugLog("   - A vuoto: " + String(voltage_no_load, 2) + "V");
    debugLog("   - Differenza: " + String(voltage_difference, 2) + "V");
    
    if (abs(voltage_difference) > 2.0f) {
        debugLog("🎯 CARICO ELETTRONICO RILEVATO!");
        debugLog("   Differenza " + String(voltage_difference, 1) + "V indica carico puramente resistivo");
        debugLog("   Il sistema userà la tensione a vuoto (" + String(voltage_no_load, 2) + "V) per le decisioni");
        
        // Imposta tensione corretta per la logica iniziale
        _status.supercap_voltage = voltage_no_load;
        
    } else if (abs(voltage_difference) < 0.5f) {
        debugLog("🔋 SUPERCAP REALI RILEVATI!");
        debugLog("   Differenza " + String(voltage_difference, 1) + "V indica veri supercondensatori");
        debugLog("   Tensione stabile: " + String(voltage_no_load, 2) + "V");
        
        // Usa la tensione rilevata
        _status.supercap_voltage = voltage_no_load;
        
    } else {
        debugLog("❓ CARICO MISTO RILEVATO!");
        debugLog("   Differenza " + String(voltage_difference, 1) + "V indica carico parzialmente capacitivo");
        debugLog("   Usando tensione a vuoto per sicurezza: " + String(voltage_no_load, 2) + "V");
        
        // Per sicurezza, usa tensione a vuoto
        _status.supercap_voltage = voltage_no_load;
    }
    
    // *** DECISIONE STRATEGIA INIZIALE BASATA SU TENSIONE REALE ***
    debugLog("🧠 DECISIONE STRATEGIA INIZIALE:");
    if (_status.supercap_voltage < _config.precharge_voltage) {
        debugLog("   Tensione " + String(_status.supercap_voltage, 2) + "V < " + String(_config.precharge_voltage, 1) + "V");
        debugLog("   → STRATEGIA: Pre-carica da batteria necessaria");
        _status.state = CHARGER_STANDBY; // Partirà con pre-carica
    } else if (_status.supercap_voltage < _config.activation_voltage) {
        debugLog("   Tensione " + String(_status.supercap_voltage, 2) + "V < " + String(_config.activation_voltage, 1) + "V");
        debugLog("   → STRATEGIA: Carica DC/DC progressiva");
        _status.state = CHARGER_STANDBY; // Partirà con DC/DC
    } else {
        debugLog("   Tensione " + String(_status.supercap_voltage, 2) + "V >= " + String(_config.activation_voltage, 1) + "V");
        debugLog("   → STRATEGIA: Mantenimento o completamento carica");
        _status.state = CHARGER_STANDBY; // Valuterà in base al target
    }
    
    debugLog("=== SISTEMA RICARICA INIZIALIZZATO ===");
    debugLog("Configurazione dinamica da EEPROM/Web attiva");
    debugLog("- Tensione ON: " + String(_config.activation_voltage, 1) + "V");
    debugLog("- Tensione OFF: " + String(_config.target_voltage, 3) + "V");
    debugLog("- Corrente max: " + String(_config.max_charge_current, 1) + "A");
    debugLog("- Tensione rilevata: " + String(_status.supercap_voltage, 2) + "V");
    debugLog("- Diagnostica abilitata: " + String(_diagnostics_enabled ? "SI" : "NO"));
    debugLog("=====================================");
    
    VERBOSE_LOG("🎉 BEGIN: Inizializzazione SupercapCharger completata con successo");
    return true;
}

// ================================================================================
// CICLO PRINCIPALE E GESTIONE STATI
// ================================================================================

/**
 * @brief Ciclo principale di aggiornamento del sistema di ricarica
 * @details Esegue il ciclo completo di controllo del sistema nell'ordine:
 * 1. Controlli di sicurezza globali (chiave sistema)
 * 2. Verifica stato sistema disabilitato
 * 3. Controllo watchdog anti-loop
 * 4. Lettura sensori ADC 
 * 5. Controlli di protezione (sovracorrente, sovratensione, temperatura)
 * 6. Aggiornamento strategia di ricarica
 * 7. Gestione macchina a stati
 * 8. Aggiornamento display
 * 
 * @section safety_checks Controlli di Sicurezza
 * - Verifica sicurezza globale sistema (chiave ON/OFF)
 * - Blocco totale in stato CHARGER_SYSTEM_DISABLED
 * - Watchdog per prevenire loop infiniti (escluso durante mantenimento)
 * 
 * @section timing Gestione Timing
 * La funzione ottimizza le prestazioni evitando operazioni ridondanti
 * e rispettando gli intervalli di timing per ADC e protezioni.
 * 
 * @note Questa funzione deve essere chiamata continuamente nel loop principale
 * @warning Non esegue operazioni se il sistema non è inizializzato o è in stato disabilitato
 */
void SupercapCharger::update() {
    if (!_initialized) {
        return;
    }
    
    // *** CONTROLLO SICUREZZA GLOBALE PRIORITARIO ***
    if (!isSystemSafeToOperate()) {
        // CHIAVE OFF: Blocco totale, nessuna operazione permessa
        return;
    }
    
    // *** CONTROLLO PRIORITARIO: BLOCCO TOTALE SE SISTEMA DISABILITATO ***
    // QUESTO DEVE ESSERE IL PRIMO CONTROLLO - PRIMA DI QUALSIASI ALTRA OPERAZIONE
    if (_status.state == CHARGER_SYSTEM_DISABLED) {
        // SICUREZZA ASSOLUTA: Se siamo in stato DISABLED, NON fare NULLA
        static unsigned long last_disabled_update_log = 0;
        if (millis() - last_disabled_update_log > 10000) { // Log ogni 10 secondi
            debugLog("🚨 UPDATE BLOCCATO: Sistema in stato CHARGER_SYSTEM_DISABLED");
            debugLog("   - NESSUNA operazione permessa (sensori, protezioni, macchina a stati)");
            debugLog("   - Solo pannello solare rimane attivo per mantenimento supercap");
            last_disabled_update_log = millis();
        }
        return; // *** USCITA IMMEDIATA - NIENTE SENSORI, NIENTE MACCHINA A STATI ***
    }
    
    // *** CONTROLLO WATCHDOG ANTI-LOOP ***
    // ESCLUSIONE MANTENIMENTO: Durante mantenimento nautico l'autoscarica è normale
    bool skip_watchdog = (_status.state == CHARGER_MAINTAINING);
    if (skip_watchdog) {
        // Log periodico per spiegare perché watchdog è disabilitato
        static unsigned long last_watchdog_skip_log = 0;
        if (millis() - last_watchdog_skip_log > 60000) { // Ogni minuto
            debugLog("🕐 WATCHDOG DISABILITATO durante mantenimento (autoscarica naturale può richiedere ore/giorni)");
            last_watchdog_skip_log = millis();
        }
    } else if (!checkChargerWatchdog()) {
        // Watchdog ha fatto reset - esci immediatamente
        return;
    }
    
    // Lettura sensori
    readSensors();
    
    // Controlli di protezione
    if (!checkProtections()) {
        return; // Protezione attivata
    }
    
    // Aggiorna strategia di ricarica
    updateChargingStrategy();
    
    // Gestisce macchina a stati
    handleStateMachine();
    
    // Aggiorna display
    updateDisplay();
}

// ================================================================================
// CONTROLLO RICARICA E GESTIONE AVVIO/ARRESTO
// ================================================================================

/**
 * @brief Avvia il processo di ricarica dei supercondensatori
 * @return true se l'avvio è riuscito, false in caso di errore o condizioni non sicure
 * 
 * @details Questa funzione gestisce l'avvio sicuro del sistema di ricarica:
 * 1. Controlli di sicurezza preliminari (chiave sistema, inizializzazione)
 * 2. Verifica che non ci sia già una ricarica in corso
 * 3. Attivazione flag di ricarica attiva
 * 4. Riabilitazione diagnostica per monitoraggio accurato
 * 5. Transizione allo stato appropriato basato sulla tensione corrente
 * 
 * @section safety_start Controlli di Sicurezza
 * - Verifica isSystemSafeToOperate() per controllo chiave
 * - Controllo inizializzazione sistema (_initialized)
 * - Prevenzione doppio avvio (_charging_active)
 * 
 * @section strategy_selection Selezione Strategia Iniziale
 * La funzione determina automaticamente la strategia di ricarica più appropriata:
 * - Pre-carica batteria: se tensione < precharge_voltage (1.6V)
 * - Carica DC/DC progressiva: se tensione < activation_voltage (13.5V)
 * - Mantenimento: se tensione >= target_voltage (14.5V)
 * 
 * @note Utilizza diagnostica automatica per decisioni accurate sulla tensione
 * @warning Non avvia se le condizioni di sicurezza non sono soddisfatte
 */
bool SupercapCharger::startCharging() {
    VERBOSE_LOG("🚀 STARTCHARGING: Inizio processo avvio ricarica");
    
    // *** CONTROLLO SICUREZZA GLOBALE PRIORITARIO ***
    if (!isSystemSafeToOperate()) {
        Serial.println("🔑 SICUREZZA: startCharging() BLOCCATO - CHIAVE OFF");
        return false;
    }
    
    if (!_initialized) {
        debugLog("ERRORE: Sistema non inizializzato!");
        Serial.println("ERRORE: Sistema NON inizializzato!");
        VERBOSE_LOG("❌ STARTCHARGING: Sistema NON inizializzato (_initialized=false)");
        return false;
    }
    VERBOSE_LOG("✅ STARTCHARGING: Sistema inizializzato correttamente");

    if (_charging_active) {
        debugLog("Ricarica già in corso");
        Serial.println("RICARICA GIÀ IN CORSO - SKIP");
        VERBOSE_LOG("ℹ️ STARTCHARGING: Ricarica già attiva (_charging_active=true)");
        return true;
    }
    VERBOSE_LOG("✅ STARTCHARGING: Sistema non attivo, procedo con avvio");
    
    Serial.println("=== PROCEDO CON NUOVA LOGICA ===");
    
    _charging_active = true;
    
    Serial.println("STEP 1: _charging_active impostato a true");
    
    // *** RIABILITA DIAGNOSTICA CON TIMING CORRETTO ***
    _diagnostics_enabled = true;
    // Reset timestamp per ritardare prima lettura di 10 secondi
    _last_diagnostic_reading = millis();
    debugLog("🔍 DIAGNOSTICA RIABILITATA con ritardo 10s per osservare carica iniziale");
    
    Serial.println("STEP 2: Diagnostica riabilitata");
    
    // *** LETTURA TENSIONE REALE SUPERCAP STABILIZZATA PER DECISIONE CORRETTA ***
    debugLog("🔍 LETTURA TENSIONE REALE SUPERCAP STABILIZZATA per decisione avvio...");
    Serial.println("STEP 3: Inizio lettura tensione reale STABILIZZATA");
    
    // *** LETTURA STABILIZZATA: SCARTA PRIMA LETTURA CORROTTA ***
    Serial.println("STEP 4: Lettura STABILIZZATA supercap (scarta prima corrotta)");
    
    // PROBLEMA IDENTIFICATO: Prima lettura ADC sempre corrotta (RAW=193 → 1.051V)
    // SOLUZIONE: Multiple letture con scarto della prima per stabilizzazione
    Serial.println("STEP 5: Scarto prima lettura e uso seconda stabilizzata");
    
    // Prima lettura (scartata) - necessaria per stabilizzazione circuito
    ADCManager::readAllChannels(true);
    delay(100); // Attesa stabilizzazione più lunga per boot
    
    // Seconda lettura stabilizzata (quella corretta)
    ADCManager::ADCValues real_adc_values = ADCManager::readAllChannels(true);
    float real_supercap_voltage = real_adc_values.voltage[3]; // PIN_ADC_SUPERCAP
    
    Serial.println("STEP 7: Tensione estratta STABILIZZATA: " + String(real_supercap_voltage, 3) + "V");
    Serial.println("       RAW ADC stabilizzato: " + String(real_adc_values.raw[3]));
    
    // *** AGGIORNA STATO CON TENSIONE REALE STABILIZZATA ***
    _status.supercap_voltage = real_supercap_voltage;
    
    Serial.println("STEP 8: Log tensione reale completato");
    
    debugLog("📊 TENSIONE REALE SUPERCAP: " + String(real_supercap_voltage, 3) + "V (lettura diretta)");
    
    // *** DECISIONE STATO BASATA SU TENSIONE REALE ***
    Serial.println("=== DEBUG DECISIONE STATO ===");
    Serial.println("real_supercap_voltage: " + String(real_supercap_voltage, 3) + "V");
    Serial.println("_config.precharge_voltage: " + String(_config.precharge_voltage, 1) + "V");
    Serial.println("_config.activation_voltage (VMin): " + String(_config.activation_voltage, 1) + "V");
    Serial.println("_config.target_voltage (VMax): " + String(_config.target_voltage, 1) + "V");
    Serial.println("Condizione 1 (< precarica): " + String(real_supercap_voltage < _config.precharge_voltage ? "TRUE" : "FALSE"));
    Serial.println("Condizione 2 (< VMin): " + String(real_supercap_voltage < _config.activation_voltage ? "TRUE" : "FALSE"));
    Serial.println("============================");
    
    // *** CONTROLLO FLAG ISTERESI PRIMA DELLA DECISIONE ***
    Serial.println("=== CONTROLLO FLAG ISTERESI ===");
    Serial.println("vmax_reached_flag: " + String(_status.vmax_reached_flag ? "TRUE" : "FALSE"));
    Serial.println("charging_allowed: " + String(_status.charging_allowed ? "TRUE" : "FALSE"));
    Serial.println("================================");
    
    debugLog("🚨 CONTROLLO FLAG ISTERESI:");
    debugLog("   vmax_reached_flag: " + String(_status.vmax_reached_flag ? "TRUE" : "FALSE"));
    debugLog("   charging_allowed: " + String(_status.charging_allowed ? "TRUE" : "FALSE"));
    
    // Determina stato iniziale basato su tensione reale (il controllo flag è ora in changeState())
    if (real_supercap_voltage < _config.precharge_voltage) {
        debugLog("✅ CONDIZIONE: " + String(real_supercap_voltage, 3) + "V < " + String(_config.precharge_voltage, 1) + "V");
        debugLog("🔋 DECISIONE: Avvio pre-carica minima (batteria) - Target: " + String(_config.precharge_voltage, 1) + "V");
        Serial.println("DECISIONE: PRE_CHARGING_MIN");
        changeState(CHARGER_PRE_CHARGING_MIN);
    } else if (real_supercap_voltage < _config.activation_voltage) {
        // *** CORREZIONE: CARICA SOLO SE SOTTO VMIN E SOPRA PRECHARGE ***
        debugLog("✅ CONDIZIONE: " + String(real_supercap_voltage, 3) + "V >= " + String(_config.precharge_voltage, 1) + "V ma < VMin " + String(_config.activation_voltage, 1) + "V");
        debugLog("⚡ DECISIONE: Avvio carica DC/DC progressiva - Target: " + String(_config.target_voltage, 1) + "V");
        Serial.println("DECISIONE: CHARGING_DC_PROGRESSIVE");
        changeState(CHARGER_CHARGING_DC_PROGRESSIVE);
    } else {
        // *** CORREZIONE BUG: CONTINUA CARICA ANCHE SE TRA VMIN E VMAX ***
        debugLog("✅ CONDIZIONE: " + String(real_supercap_voltage, 3) + "V >= VMin " + String(_config.activation_voltage, 1) + "V");
        
        // Calcola target nautico per verifica
        float nautical_target = _config.target_voltage - 0.40f; // Target nautico (VMax - 400mV) - UNIFICATO
        
        Serial.println("=== CONTROLLO TARGET NAUTICO AL BOOT ===");
        Serial.println("target_voltage (EEPROM): " + String(_config.target_voltage, 1) + "V");
        Serial.println("nautical_target: " + String(nautical_target, 3) + "V");
        Serial.println("real_supercap_voltage: " + String(real_supercap_voltage, 3) + "V");
        Serial.println("Test: " + String(real_supercap_voltage, 3) + "V >= " + String(nautical_target, 3) + "V ? " + String(real_supercap_voltage >= nautical_target ? "SÌ" : "NO"));
        Serial.println("=========================================");
        
        if (real_supercap_voltage >= nautical_target) {
            // *** SOLO SE GIÀ RAGGIUNTO TARGET NAUTICO: MAINTAINING ***
            debugLog("✅ TARGET NAUTICO GIÀ RAGGIUNTO: " + String(real_supercap_voltage, 3) + "V >= " + String(nautical_target, 3) + "V");
            debugLog("🚢 DECISIONE: Mantenimento immediato (target nautico completato)");
            
            // Imposta flag isteresi per maintaining nautico
            _status.vmax_reached_flag = true;
            _status.charging_allowed = false;
            
            Serial.println("DECISIONE: MAINTAINING (TARGET NAUTICO COMPLETATO)");
            changeState(CHARGER_MAINTAINING);
        } else {
            // *** LOGICA INTERRUTTORE SEMPLICE: CONTROLLO ISTERESI ***
            // Se flag isteresi attivo = sistema è SPENTO, può riaccendersi solo quando scende a VMin
            if (_status.vmax_reached_flag) {
                // CONTROLLO SOGLIA RIACCENSIONE (VMin)
                if (real_supercap_voltage <= _config.activation_voltage) {
                    debugLog("🟢 INTERRUTTORE SI RIACCENDE: Tensione scesa a VMin");
                    debugLog("   Supercap: " + String(real_supercap_voltage, 3) + "V <= VMin: " + String(_config.activation_voltage, 3) + "V");
                    debugLog("   🔄 RESET FLAG ISTERESI - Riparte nuovo ciclo di carica");
                    
                    // Reset flag isteresi - nuovo ciclo
                    _status.vmax_reached_flag = false;
                    _status.charging_allowed = true;
                    _status.converter_voltage = 0.0f;
                    
                    Serial.println("DECISIONE: CHARGING_DC_PROGRESSIVE (RIACCENSIONE A VMIN)");
                    changeState(CHARGER_CHARGING_DC_PROGRESSIVE);
                } else {
                    debugLog("🔴 INTERRUTTORE SPENTO: Tensione ancora sopra VMin");
                    debugLog("   Supercap: " + String(real_supercap_voltage, 3) + "V > VMin: " + String(_config.activation_voltage, 3) + "V");
                    debugLog("   🛑 ATTESA ISTERESI: Sistema resta spento fino a VMin");
                    
                    Serial.println("DECISIONE: MAINTAINING (ATTESA DISCESA A VMIN)");
                    // Mantieni stato MAINTAINING con flag attivi
                    return true;
                }
            } else {
                // Flag isteresi NON attivo = sistema può caricare normalmente
                debugLog("🚀 CARICA NORMALE: Flag isteresi non attivi");
                debugLog("   Supercap: " + String(real_supercap_voltage, 3) + "V tra VMin e target nautico");
                debugLog("   🔋 DECISIONE: Carica DC/DC verso target nautico");
                
                // Sistema può caricare
                _status.charging_allowed = true;
                
                Serial.println("DECISIONE: CHARGING_DC_PROGRESSIVE (CARICA NORMALE)");
                changeState(CHARGER_CHARGING_DC_PROGRESSIVE);
            }
        }
    }
    
    debugLog("🚀 Sistema avviato con logica automatica corretta");
    return true;
}

bool SupercapCharger::stopCharging(bool emergency) {
    if (emergency) {
        debugLog("ARRESTO DI EMERGENZA RICARICA!");
    } else {
        debugLog("Arresto normale ricarica");
    }
    
    // Disabilita tutte le fonti
    disableAllSources();
    
    _charging_active = false;
    
    if (emergency) {
        changeState(CHARGER_ERROR);
        activateProtection(ERROR_HARDWARE_FAILURE);
    } else {
        changeState(CHARGER_STANDBY);
    }
    
    return true;
}

// === LETTURA SENSORI ===

void SupercapCharger::readSensors() {
    VERBOSE_LOG("📊 READSENSORS: Inizio lettura sensori ADC");
    
    // Legge tutti i canali ADC
    ADCManager::ADCValues adc_values = ADCManager::readAllChannels(true);
    
    // *** DEBUG IMMEDIATO SUPERCAP PER PROBLEMA DISCREPANZA ***
    Serial.println("🔍 DEBUG ADC SUPERCAP DETTAGLIO:");
    Serial.println("   RAW ADC[3]: " + String(adc_values.raw[3]) + " (0-4095)");
    Serial.println("   Tensione convertita: " + String(adc_values.voltage[3], 3) + "V");
    Serial.println("   Fattore conversione: " + String(ADC_VSUPERCAP_FACTOR, 4));
    Serial.println("   Calcolo: " + String(adc_values.raw[3]) + " * (3.3/4095) * " + String(ADC_VSUPERCAP_FACTOR, 4) + " = " + String(adc_values.voltage[3], 3) + "V");
    
    // *** FIX CRITICO: USA SENSOR CACHE PER CONSISTENZA CON DISPLAY/WEB ***
    // PROBLEMA: ADC separati causano discrepanze tra SupercapCharger e display
    // SOLUZIONE: Usa sempre SensorCache per valori consistenti
    
    // Prova prima con SensorCache per consistenza
    bool use_cache = false;
    try {
        SensorCache cached_data = SensorCacheManager::getFreshData(2000); // Max 2s old
        if (cached_data.adcValid) {
            _status.battery_voltage = cached_data.batteryVoltage;
            _status.solar_voltage = cached_data.solarVoltage;
            _status.supercap_voltage = cached_data.supercapVoltage;  // *** STESSO VALORE DEL DISPLAY! ***
            use_cache = true;
            
            debugLog("✅ CACHE SYNC: Uso valori SensorCache (CONSISTENTI con display/web)");
            debugLog("   🔋 Supercap da cache: " + String(_status.supercap_voltage, 3) + "V (STESSO del display)");
        }
    } catch (...) {
        // Fallback se cache non disponibile
        debugLog("⚠️ CACHE: Non disponibile, uso ADC diretto");
    }
    
    // Fallback ad ADC diretto solo se cache non disponibile
    if (!use_cache) {
    _status.battery_voltage = adc_values.voltage[0];      // PIN_ADC_BATT
    _status.solar_voltage = adc_values.voltage[2];        // PIN_ADC_SOLAR  
        _status.supercap_voltage = adc_values.voltage[3];     // PIN_ADC_SUPERCAP - FALLBACK
        
        debugLog("🔄 ADC FALLBACK: Cache non disponibile, uso lettura diretta");
    }
    
    VERBOSE_LOG("📊 READSENSORS: Tensioni aggiornate - Batt:" + String(_status.battery_voltage, 3) + 
               "V, Solar:" + String(_status.solar_voltage, 3) + 
               "V, Supercap:" + String(_status.supercap_voltage, 3) + 
               "V [" + String(use_cache ? "CACHE" : "ADC") + "]");
    
    // *** FIX LOOP INFINITO: RESET AUTOMATICO converter_voltage QUANDO SUPERCAP SCARICO ***
    static float last_supercap_for_reset_check = 0.0f;
    static bool reset_already_applied = false; // Previene reset multipli
    const float RESET_THRESHOLD = 5.0f; // Aumentato a 5V per sicurezza (era 3V)
    
    // *** RESET FORZATO: Se supercap sotto 5V, reset sempre (senza condizioni sui valori precedenti) ***
    if (_status.supercap_voltage < RESET_THRESHOLD) {
        if (!reset_already_applied) {
            // Prima volta sotto soglia - applica reset
            debugLog("🔄 RESET AUTOMATICO FORZATO: Supercap " + String(_status.supercap_voltage, 3) + "V < " + String(RESET_THRESHOLD, 1) + "V");
            debugLog("   converter_voltage: " + String(_status.converter_voltage, 3) + "V → 0V (reset stato)");
            debugLog("   🎯 PROSSIMA CARICA: Partirà correttamente da 8V invece di " + String(_status.converter_voltage, 3) + "V");
            
            _status.converter_voltage = 0.0f; // Reset a 0 per forzare ripartenza da 8V
            reset_already_applied = true; // Previeni reset multipli
            
            // Reset anche altri flag di progressione se necessario
            if (_status.dcdc_enabled) {
                disableDCDCCharging(); // Spegni DC/DC se acceso
            }
            
            debugLog("✅ RESET COMPLETATO: Prossima carica partirà linearmente da 8V");
        }
    } else if (_status.supercap_voltage > RESET_THRESHOLD + 1.0f) {
        // Sopra 6V - reset del flag per permettere futuro reset
        reset_already_applied = false;
    }
    
    last_supercap_for_reset_check = _status.supercap_voltage; // Aggiorna valore precedente
    
    // *** LETTURA CORRENTE INTELLIGENTE: SOLO QUANDO DC/DC ATTIVO ***
    static float last_valid_current = 0.0f; // Mantiene ultimo valore valido
    
    if (_status.dcdc_enabled && _status.active_source == SOURCE_DC_CONV) {
        // DC/DC attivo: leggi corrente reale
    float new_current = ADCManager::readCurrentAmpere();
    filterCurrent(new_current);
    _status.charge_current = new_current;
        last_valid_current = new_current; // Salva come ultimo valore valido
        VERBOSE_LOG("📊 READSENSORS: Corrente DC/DC ATTIVO - Raw:" + String(new_current, 3) + "A, Filtered:" + String(_status.charge_current, 3) + "A");
    } else if (_status.battery_enabled && _status.active_source == SOURCE_BATTERY) {
        // Batteria attiva: leggi corrente (pre-carica)
        float new_current = ADCManager::readCurrentAmpere();
        filterCurrent(new_current);
        _status.charge_current = new_current;
        last_valid_current = new_current;
        VERBOSE_LOG("📊 READSENSORS: Corrente BATTERIA ATTIVA - Raw:" + String(new_current, 3) + "A, Filtered:" + String(_status.charge_current, 3) + "A");
    } else if (_status.solar_enabled && _status.active_source == SOURCE_SOLAR) {
        // Solare attivo: leggi corrente
        float new_current = ADCManager::readCurrentAmpere();
        filterCurrent(new_current);
        _status.charge_current = new_current;
        last_valid_current = new_current;
        VERBOSE_LOG("📊 READSENSORS: Corrente SOLARE ATTIVO - Raw:" + String(new_current, 3) + "A, Filtered:" + String(_status.charge_current, 3) + "A");
    } else {
        // Nessuna fonte attiva: mantieni ultimo valore valido ma decadimento graduale
        _status.charge_current = last_valid_current * 0.9f; // Decadimento del 10%
        if (_status.charge_current < 0.01f) {
            _status.charge_current = 0.0f; // Azzera se troppo piccolo
        }
        VERBOSE_LOG("📊 READSENSORS: NESSUNA FONTE ATTIVA - Corrente mantenuta: " + String(_status.charge_current, 3) + "A (ultimo valido: " + String(last_valid_current, 3) + "A)");
    }
    
    // DEBUG FORZATO: Log valori ADC per diagnosi OGNI VOLTA all'inizio
    static bool initial_debug_done = false;
    static unsigned long last_adc_debug = 0;
    if (!initial_debug_done || (millis() - last_adc_debug > 5000)) { // Ogni 5 secondi
        // SEMPRE stampa i primi 10 log per debug immediato
        if (!initial_debug_done) {
            debugLog("🔍 DEBUG ADC INIZIALE:");
            debugLog("   RAW ADC[0] (Batt): " + String(adc_values.raw[0]) + " → " + String(_status.battery_voltage, 2) + "V");
            debugLog("   RAW ADC[2] (Solar): " + String(adc_values.raw[2]) + " → " + String(_status.solar_voltage, 2) + "V");
            debugLog("   RAW ADC[3] (Supercap): " + String(adc_values.raw[3]) + " → " + String(_status.supercap_voltage, 2) + "V");
            debugLog("   Corrente: " + String(_status.charge_current, 2) + "A (fonte: " + String((int)_status.active_source) + ")");
            debugLog("   Min batteria config: " + String(_config.min_battery_voltage, 1) + "V");
            
            VERBOSE_LOG("🔍 READSENSORS: DEBUG INIZIALE COMPLETATO");
            // Verifica se valori sono ragionevoli
            if (_status.battery_voltage < 0.1f && _status.solar_voltage < 0.1f && _status.supercap_voltage < 0.1f) {
                VERBOSE_LOG("❌ READSENSORS: TUTTI I VALORI ADC SONO PRATICAMENTE ZERO! Possibile problema hardware");
            }
            if (_status.battery_voltage < _config.min_battery_voltage) {
                VERBOSE_LOG("⚠️ READSENSORS: Tensione batteria (" + String(_status.battery_voltage, 2) + "V) sotto minimo (" + String(_config.min_battery_voltage, 1) + "V)");
            }
            
            initial_debug_done = true;
        } else {
            debugLog("ADC LETTURE: Batt=" + String(_status.battery_voltage, 2) + "V, Solar=" + String(_status.solar_voltage, 2) + "V, Supercap=" + String(_status.supercap_voltage, 2) + "V, I=" + String(_status.charge_current, 2) + "A (fonte:" + String((int)_status.active_source) + ")");
            VERBOSE_LOG("📊 READSENSORS: Log periodico ADC completato");
        }
        last_adc_debug = millis();
    }
    
    // *** LETTURA TEMPERATURA REALE DAI SENSORI - SICUREZZA ANTI-INCENDIO ***
    // IMPORTANTE: Dopo il diodo bruciato, lettura OBBLIGATORIA sensori di temperatura
    if (_temp_sensor && _temp_sensor->isInitialized()) {
        std::vector<float> temperatures = _temp_sensor->readTemperatures();
        if (!temperatures.empty()) {
            // Trova la temperatura MASSIMA tra tutti i sensori
            float max_temp = -999.0f;
            bool valid_reading = false;
            
            for (size_t i = 0; i < temperatures.size() && i < 3; i++) {
                if (!isnan(temperatures[i]) && temperatures[i] > -50.0f && temperatures[i] < 150.0f) {
                    if (temperatures[i] > max_temp) {
                        max_temp = temperatures[i];
                    }
                    valid_reading = true;
                    debugLog("🌡️ SENSORE TEMP #" + String(i) + ": " + String(temperatures[i], 1) + "°C");
                }
            }
            
            if (valid_reading) {
                _status.temperature = max_temp;
                debugLog("🌡️ TEMPERATURA MASSIMA RILEVATA: " + String(_status.temperature, 1) + "°C (sicurezza anti-incendio)");
            } else {
                _status.temperature = 85.0f; // CONSERVATIVO: Assumere alta se sensori falliscono
                debugLog("⚠️ ERRORE LETTURA SENSORI: Assumo 85°C per sicurezza anti-incendio");
            }
        } else {
            _status.temperature = 85.0f; // CONSERVATIVO: Assumere alta se nessun sensore
            debugLog("⚠️ NESSUN SENSORE TEMPERATURA: Assumo 85°C per sicurezza anti-incendio");
        }
    } else {
        _status.temperature = 80.0f; // CONSERVATIVO: Se sensori non inizializzati
        debugLog("⚠️ SENSORI NON INIZIALIZZATI: Assumo 80°C per sicurezza anti-incendio");
    }
    VERBOSE_LOG("🔥 SICUREZZA: Temperatura per controlli termici: " + String(_status.temperature, 1) + "°C");
    
    // Calcola efficienza se in carica
    if (_charging_active && _status.charge_current > 0.1f) {
        _status.efficiency = calculateEfficiency();
        VERBOSE_LOG("⚡ READSENSORS: Efficienza calcolata: " + String(_status.efficiency, 1) + "%");
        
        // *** NUOVO: CONTROLLO FEEDBACK CORRENTE INTELLIGENTE ***
        if (_config.enable_current_feedback && _status.state == CHARGER_CHARGING_DC_PROGRESSIVE) {
            performCurrentFeedbackControl();
            optimizeChargeEfficiency();
        }
        
    } else {
        VERBOSE_LOG("⚡ READSENSORS: Skip calcolo efficienza (charging_active=" + String(_charging_active) + ", current=" + String(_status.charge_current, 2) + "A)");
    }
    
    VERBOSE_LOG("✅ READSENSORS: Lettura sensori completata");
}

// === PROTEZIONI ===

bool SupercapCharger::checkProtections() {
    // Reset errore se era temporaneo
    if (_status.error != ERROR_NONE && _status.state != CHARGER_ERROR) {
        _status.error = ERROR_NONE;
    }
    
    // PROTEZIONE SOVRACORRENTE DISABILITATA - DC/DC ha protezione hardware integrata
    // if (!checkOvercurrentProtection()) return false;
    
    // *** PROTEZIONI DISABILITATE PER RICHIESTA UTENTE ***
    // Il sistema continuera' a caricare senza interruzioni
    // SOLO protezioni di emergenza assoluta rimangono attive
    
    // Protezione sovratensione supercondensatori - DISABILITATA ECCETTO EMERGENZA
    if (!checkOvervoltageProtection()) return false;
    
    // Protezione sovratemperatura - DISABILITATA ECCETTO EMERGENZA
    if (!checkOvertemperatureProtection()) return false;
    
    // Protezione sottotensione batteria - DISABILITATA
    // if (!checkUndervoltageProtection()) return false;
    
    return true;
}

bool SupercapCharger::checkOvercurrentProtection() {
    // *** PROTEZIONE SOVRACORRENTE MODIFICATA - SOLO EMERGENZA CORTOCIRCUITO ***
    
    // *** SOGLIE FISSE BASATE SU SPECIFICHE DCDC (Max 15A) ***
    float max_current = 15.0f; // 15A - Limite per evitare surriscaldamento
    float warning_current = 12.0f; // 12A - Warning (80% del massimo)
    float protection_current = 13.0f; // 13A - Protezione attiva (87% del massimo)
    float emergency_current = 15.0f; // 15A - Limite assoluto per evitare surriscaldamento
    
    // *** LIVELLO 1: EMERGENZA CORTOCIRCUITO (>15A) - Spegnimento immediato ***
    // MODIFICATO: Considera solo correnti realmente elevate, ignora letture 0/basse del sensore
    if (_status.charge_current > emergency_current) {
        debugLog("🚨 EMERGENZA CORTOCIRCUITO: Corrente " + String(_status.charge_current, 1) + "A > " + String(emergency_current, 1) + "A");
        debugLog("   Possibile cortocircuito supercap - SPEGNIMENTO IMMEDIATO");
        debugLog("   📊 SENSORE: Ignora letture < 5A per evitare falsi allarmi");
        activateProtection(ERROR_OVERCURRENT);
        return false;
    }
    
    // *** LIVELLO 2: PROTEZIONE ATTIVA (>10A) - Controllo persistenza ***
    static unsigned long high_current_start = 0;
    static int high_current_violations = 0;
    
    // *** PROTEZIONE ATTIVA IMMEDIATA (>15A) - Riduzione immediata ***
    if (_status.charge_current > max_current) {
        debugLog("🚨 CORRENTE LIMITE SUPERATA: " + String(_status.charge_current, 1) + "A > " + String(max_current, 1) + "A");
        debugLog("   🔧 RIDUZIONE IMMEDIATA TENSIONE DC/DC per limitare corrente");
        
        // Riduzione immediata della tensione DC/DC
        if (_status.active_source == SOURCE_DC_CONV && _status.dcdc_enabled) {
            float reduced_voltage = _status.converter_voltage - 2.0f; // Riduzione 2V immediata
            reduced_voltage = max(reduced_voltage, _config.dcdc_min_voltage);
            updateDCDCVoltageGradually(reduced_voltage);
            
            debugLog("   📉 DC/DC ridotto da " + String(_status.converter_voltage + 2.0f, 1) + "V a " + String(reduced_voltage, 1) + "V");
        }
        
        // Aggiorna anche la protezione MCP4161
        if (_mcp_manager) {
            bool mcp_updated = _mcp_manager->setOverCurrentProtection(max_current);
            if (mcp_updated) {
                debugLog("   🔧 MCP4161 aggiornato a " + String(max_current, 1) + "A");
            }
        }
        
        high_current_start = millis();
        high_current_violations = 1;
        
    } else if (_status.charge_current > protection_current) {
        if (high_current_start == 0) {
            high_current_start = millis();
            high_current_violations = 1;
            debugLog("⚠️ CORRENTE ALTA: " + String(_status.charge_current, 1) + "A > " + String(protection_current, 1) + "A (prima violazione)");
            debugLog("   📊 SENSORE: Protezione attiva per correnti > " + String(protection_current, 1) + "A");
        } else {
            high_current_violations++;
            unsigned long duration = millis() - high_current_start;
            
            debugLog("⚠️ CORRENTE ALTA PERSISTENTE: " + String(_status.charge_current, 1) + "A per " + String(duration) + "ms (violazione #" + String(high_current_violations) + ")");
            
            // Azioni progressive
            if (duration > 500) { // Persistente per >500ms (ridotto da 1000ms)
                debugLog("🔧 RIDUZIONE GRADUALE TENSIONE per limitare corrente");
                if (_status.active_source == SOURCE_DC_CONV && _status.dcdc_enabled) {
                    float reduced_voltage = _status.converter_voltage - 0.5f; // Riduzione 0.5V
                    reduced_voltage = max(reduced_voltage, _config.dcdc_min_voltage);
                    updateDCDCVoltageGradually(reduced_voltage);
                }
            }
            
            if (duration > 3000 && high_current_violations > 5) { // >3 secondi e molte violazioni
                debugLog("❌ CORRENTE PERSISTENTEMENTE ALTA: Spegnimento temporaneo");
                disableDCDCCharging();
                delay(2000); // Pausa 2 secondi per stabilizzazione
                
                // Riavvio con tensione molto ridotta
                float safe_voltage = _status.supercap_voltage + 0.5f;
                safe_voltage = min(safe_voltage, _config.target_voltage - 1.0f);
                debugLog("🔄 RIAVVIO SICURO: DC/DC a " + String(safe_voltage, 1) + "V");
                enableDCDCCharging(safe_voltage);
                
                // Reset contatori
                high_current_start = 0;
                high_current_violations = 0;
            }
        }
        return true; // Continua con controlli
    } else {
        // Reset contatori se corrente rientra
        if (high_current_start != 0) {
            debugLog("✅ CORRENTE RIENTRATA: " + String(_status.charge_current, 1) + "A < " + String(protection_current, 1) + "A");
            high_current_start = 0;
            high_current_violations = 0;
        }
    }
    
    // *** LIVELLO 3: WARNING (>6A) - Solo log ***
    if (_status.charge_current > warning_current) {
        static unsigned long last_warning = 0;
        if (millis() - last_warning > 10000) { // Log ogni 10 secondi
            debugLog("ℹ️ CORRENTE ELEVATA: " + String(_status.charge_current, 1) + "A > " + String(warning_current, 1) + "A (normale durante carica rapida)");
            last_warning = millis();
        }
    }
    
    return true;
}

bool SupercapCharger::checkOvervoltageProtection() {
    // *** FIX CRITICO: USA SEMPRE SENSOR CACHE PER PROTEZIONI ***
    // PROBLEMA: getSupercapVoltageForDecision può restituire valori obsoleti
    // SOLUZIONE: Usa sempre SensorCache per consistenza con display/web
    
    float real_supercap_voltage = 0.0f;
    bool use_cache = false;
    
    // Prova prima con SensorCache per consistenza
    try {
        SensorCache cached_data = SensorCacheManager::getFreshData(1000); // Max 1s old per protezioni
        if (cached_data.adcValid && cached_data.supercapVoltage > 0.1f) {
            real_supercap_voltage = cached_data.supercapVoltage;
            use_cache = true;
            debugLog("🔧 PROTEZIONE: Uso valore cache " + String(real_supercap_voltage, 3) + "V (consistente con display)");
        }
    } catch (...) {
        // Fallback a metodo originale
        debugLog("⚠️ PROTEZIONE: Cache non disponibile, uso metodo originale");
    }
    
    // Se cache non disponibile, usa metodo originale
    if (!use_cache) {
        real_supercap_voltage = getSupercapVoltageForDecision(PROTECTION_CHECK);
        debugLog("🔧 PROTEZIONE: Uso metodo originale " + String(real_supercap_voltage, 3) + "V");
    }
    
    _status.supercap_voltage = real_supercap_voltage;
    
    debugLog("🔍 CONTROLLO TENSIONE REALE: " + String(real_supercap_voltage, 3) + "V (target: " + String(_config.target_voltage, 1) + "V)");
    
    // *** SUPERPROTEZIONE RICHIESTA DA UTENTE ***
    // Protezione emergenza a VMax + 0.5V invece di +2V per maggiore sicurezza
    float emergency_threshold = _config.target_voltage + 0.5f;    // +500mV - SUPERPROTEZIONE
    
    debugLog("📊 SUPERPROTEZIONE ATTIVA:");
    debugLog("   - EMERGENZA SUPERPROTETTA: " + String(emergency_threshold, 3) + "V (+500mV)");
    debugLog("   - Tensione attuale: " + String(real_supercap_voltage, 3) + "V");
    debugLog("   - SE SUPERA +500mV: STACCO TUTTO FINO A VMIN");
    
    // *** SUPERPROTEZIONE: STACCO TUTTO SE SUPERA VMAX + 0.5V ***
    if (real_supercap_voltage > emergency_threshold) {
        debugLog("🚨 SUPERPROTEZIONE ATTIVATA: " + String(real_supercap_voltage, 3) + "V > " + String(emergency_threshold, 3) + "V");
        debugLog("   Overshoot oltre sicurezza: +" + String((real_supercap_voltage - _config.target_voltage) * 1000, 0) + "mV");
        debugLog("   🛡️ STACCO TUTTO - NON SI RIATTIVA FINO A VMIN " + String(_config.activation_voltage, 1) + "V");
        activateProtection(ERROR_OVERVOLTAGE_SUPERCAP);
        return false;
    }
    
    // TUTTE LE ALTRE PROTEZIONI DISABILITATE - CARICA CONTINUA
    debugLog("✅ PROTEZIONE DISABILITATA: Carica continua senza interruzioni");
    
    // Nota: Le fonti sono già riattivate automaticamente dal sistema intelligente
    
    return true;
}

bool SupercapCharger::checkOvertemperatureProtection() {
    // *** PROTEZIONI TERMICHE RIATTIVATE - SICUREZZA ANTI-INCENDIO ***
    // IMPORTANTE: Dopo il diodo bruciato, protezioni OBBLIGATORIE per evitare incendi
    
    float warning_temp = 55.0f;      // 55°C - Warning precoce (era 70°C)
    float protection_temp = 65.0f;   // 65°C - Protezione attiva (era 80°C)
    float emergency_temp = 75.0f;    // 75°C - Emergenza assoluta (era 90°C)
    
    debugLog("🔥 CONTROLLO TEMPERATURA ANTI-INCENDIO: " + String(_status.temperature, 1) + "°C");
    debugLog("   - WARNING: >" + String(warning_temp, 1) + "°C");
    debugLog("   - PROTEZIONE: >" + String(protection_temp, 1) + "°C");
    debugLog("   - EMERGENZA: >" + String(emergency_temp, 1) + "°C");
    
    // *** EMERGENZA ASSOLUTA (>75°C) - Spegnimento immediato TUTTO ***
    if (_status.temperature > emergency_temp) {
        debugLog("🚨🔥 EMERGENZA TEMPERATURA CRITICA: " + String(_status.temperature, 1) + "°C > " + String(emergency_temp, 1) + "°C");
        debugLog("   🚨 SPEGNIMENTO IMMEDIATO TUTTO - RISCHIO INCENDIO");
        activateProtection(ERROR_OVERTEMPERATURE);
        return false;
    }
    
    // *** PROTEZIONE ATTIVA (>65°C) - Spegne DC/DC, mantiene solo solare ***
    if (_status.temperature > protection_temp) {
        debugLog("🛡️🔥 PROTEZIONE TERMICA ATTIVA: " + String(_status.temperature, 1) + "°C > " + String(protection_temp, 1) + "°C");
        
        // Spegne DC/DC e batteria (fonti ad alta corrente)
        if (_status.dcdc_enabled) {
            debugLog("   🔌 SPEGNIMENTO DC/DC per sovratemperatura");
            disableDCDCCharging();
        }
        if (_status.battery_enabled) {
            debugLog("   🔋 SPEGNIMENTO BATTERIA per sovratemperatura");
            disableBatteryCharging();
        }
        
        // Mantiene solo solare (bassa corrente, sicuro)
        if (!_status.solar_enabled && isSolarAvailable()) {
            debugLog("   ☀️ MANTENGO SOLO SOLARE (bassa corrente, sicuro)");
            enableSolarCharging();
        }
        
        // Se neanche solare disponibile, ferma tutto
        if (!isSolarAvailable()) {
            debugLog("   ❌ NESSUNA FONTE SICURA: SPEGNIMENTO TOTALE");
            disableAllSources();
            changeState(CHARGER_STANDBY);
        }
        
        return true; // Non blocca completamente, ma limita le fonti
    }
    
    // *** WARNING (>55°C) - Solo riduzione corrente ***
    if (_status.temperature > warning_temp) {
        static unsigned long last_temp_warning = 0;
        if (millis() - last_temp_warning > 5000) { // Warning ogni 5 secondi
            debugLog("⚠️🌡️ TEMPERATURA ELEVATA: " + String(_status.temperature, 1) + "°C > " + String(warning_temp, 1) + "°C");
            debugLog("   🔧 RIDUZIONI: Limito corrente e rallento incrementi");
            last_temp_warning = millis();
        }
        
        // Limita corrente se DC/DC attivo
        if (_status.dcdc_enabled && _mcp_manager) {
            float reduced_current = min(_config.max_charge_current * 0.5f, 3.0f); // Max 3A quando caldo
            _mcp_manager->setOverCurrentProtection(reduced_current);
            debugLog("   🔧 CORRENTE RIDOTTA a " + String(reduced_current, 1) + "A per temperatura");
        }
    }
    
    debugLog("✅ TEMPERATURA SICURA: Carica normale consentita");
    return true;
}

bool SupercapCharger::checkUndervoltageProtection() {
    // Protezione critica (<10.5V)
    if (_status.battery_voltage < _config.min_battery_voltage) {
        if (_status.active_source == SOURCE_BATTERY || _status.active_source == SOURCE_DC_CONV) {
            if (!isSolarAvailable()) {
                debugLog("PROTEZIONE: Batteria scarica e solare non disponibile");
                activateProtection(ERROR_UNDERVOLTAGE_BATTERY);
                return false;
            } else {
                debugLog("Batteria scarica, passaggio a solare");
                changeState(CHARGER_CHARGING_SOLAR);
            }
        }
    }
    
    // Warning (<11.0V)
    if (_status.battery_voltage < 11.0f && _status.active_source == SOURCE_DC_CONV) {
        debugLog("WARNING: Batteria bassa, limitazione convertitore");
        if (isSolarAvailable()) {
            changeState(CHARGER_CHARGING_SOLAR);
        }
    }
    
    return true;
}

void SupercapCharger::activateProtection(ChargerError error) {
    _status.error = error;
    _status.protection_start_time = millis();
    disableAllSources();
    changeState(CHARGER_PROTECTION_ACTIVE);
    debugLog("Protezione attivata: " + getErrorDescription());
}

// === GESTIONE STATI ===

void SupercapCharger::handleStateMachine() {
    // *** CORREZIONE BUG: RISPETTA ISTERESI VMIN/VMAX ***
    // NON fare rivalutazione se siamo in MAINTAINING - rispetta solo Vmin!
    if (_status.state == CHARGER_CHARGING_DC_PROGRESSIVE && 
        _status.supercap_voltage < _config.precharge_voltage) {
        
        debugLog("🔄 RIVALUTAZIONE STRATEGIA: Tensione supercap " + String(_status.supercap_voltage, 3) + "V < " + String(_config.precharge_voltage, 1) + "V");
        debugLog("   Sistema era in DC/DC ma tensione è scesa sotto soglia precarica");
        debugLog("   → CORREZIONE: Passaggio a precarica batteria");
        
        changeState(CHARGER_PRE_CHARGING_MIN);
        return;
    }
    
    // *** BUG FIX CRITICO: NON INTERROMPERE handleMaintainingState() ***
    if (_status.state == CHARGER_MAINTAINING) {
        debugLog("🛡️ STATO MAINTAINING: Permettere handleMaintainingState() per controllo VMin");
        // *** NON RETURN QUI - DEVE ANDARE ALLO SWITCH PER CHIAMARE handleMaintainingState() ***
    }
    
    // *** CONTROLLO PREVENTIVO: BATTERIA DISPONIBILE ***
    // Se siamo in DC/DC ma batteria è scarica, potrebbe essere un problema
    if (_status.state == CHARGER_CHARGING_DC_PROGRESSIVE && 
        _status.battery_voltage < _config.min_battery_voltage) {
        
        debugLog("⚠️ ATTENZIONE: Sistema in DC/DC ma batteria " + String(_status.battery_voltage, 2) + "V < " + String(_config.min_battery_voltage, 1) + "V");
        debugLog("   Questo potrebbe causare problemi se DC/DC fallisce");
        
        // Se anche supercap è basso, forza precarica
        if (_status.supercap_voltage < _config.precharge_voltage + 0.5f) {
            debugLog("   Supercap anche basso (" + String(_status.supercap_voltage, 3) + "V), ma batteria scarica");
            debugLog("   → ERRORE: Nessuna fonte disponibile per precarica");
            activateProtection(ERROR_UNDERVOLTAGE_BATTERY);
            return;
        }
    }
    
    switch (_status.state) {
        case CHARGER_STANDBY:
            handleStandbyState();
            break;
            
        case CHARGER_PRE_CHARGING_MIN:
            handlePreChargingMinState();
            break;
            
        case CHARGER_CHARGING_DC_PROGRESSIVE:
            handleChargingDCProgressiveState();
            break;
            
        case CHARGER_CHARGING_SOLAR:
            handleChargingSolarState();
            break;
            
        case CHARGER_MAINTAINING:
            handleMaintainingState();
            break;
            
        case CHARGER_ERROR:
            handleErrorState();
            break;
            
        case CHARGER_PROTECTION_ACTIVE:
            handleProtectionActiveState();
            break;
            
        case CHARGER_SYSTEM_DISABLED:
            handleSystemDisabledState();
            break;
    }
}

void SupercapCharger::handleStandbyState() {
    // Monitoraggio ogni 5 secondi
    static unsigned long last_standby_check = 0;
    if (millis() - last_standby_check < _config.standby_check_interval) return;
    last_standby_check = millis();
    
    // *** CORREZIONE BUG: Auto-start SOLO se sotto Vmin (isteresi corretta) ***
    if (_auto_source_selection && !_charging_active) {
        float reactivation_threshold = _config.activation_voltage; // Vmin configurato
        
        if (_status.supercap_voltage < reactivation_threshold) {
            // Sotto VMin: riattiva carica
            if (_status.battery_voltage > _config.min_battery_voltage || isSolarAvailable()) {
                debugLog("🔄 Auto-start ISTERESI CORRETTA: " + String(_status.supercap_voltage, 3) + "V < " + String(reactivation_threshold, 3) + "V (Vmin)");
                debugLog("   Sistema rispetta isteresi: riattiva solo sotto Vmin, ferma a Vmax");
                startCharging();
            }
        }         else if (getSupercapVoltageForDecision(CRITICAL_DECISION) >= _config.activation_voltage && getSupercapVoltageForDecision(CRITICAL_DECISION) < (_config.target_voltage - 0.70f)) {
            // *** CORREZIONE CRITICA: DA VMIN A TARGET NAUTICO DEVE CONTINUARE CARICA DC/DC ***
            debugLog("🔧 CORREZIONE: Tensione " + String(_status.supercap_voltage, 3) + "V tra VMin e target nautico");
            debugLog("   VMin: " + String(_config.activation_voltage, 3) + "V, Target nautico: " + String(_config.target_voltage - 0.40f, 3) + "V");
            debugLog("   → CONTINUA CARICA DC/DC PROGRESSIVA fino al target nautico");
            
            // Reset flag per permettere carica progressiva
            _status.vmax_reached_flag = false;
            _status.charging_allowed = true;
            
            changeState(CHARGER_CHARGING_DC_PROGRESSIVE);
        } else if (getSupercapVoltageForDecision(CRITICAL_DECISION) >= (_config.target_voltage - 0.40f)) {
            // *** TARGET NAUTICO RAGGIUNTO: ORA SÌ MAINTAINING ***
            debugLog("🚢 TARGET NAUTICO RAGGIUNTO: Tensione " + String(_status.supercap_voltage, 3) + "V >= " + String(_config.target_voltage - 0.40f, 3) + "V");
            debugLog("   → PASSAGGIO A MAINTAINING nautico");
            
            // Imposta flag per maintaining
            _status.vmax_reached_flag = true;
            _status.charging_allowed = false;
            
            changeState(CHARGER_MAINTAINING);
        } else {
            // Sopra VMax: log periodico
            static unsigned long lastLogTime = 0;
            if (millis() - lastLogTime > 30000) { // Ogni 30 secondi
                lastLogTime = millis();
                debugLog("💤 AUTO-START: Tensione " + String(_status.supercap_voltage, 3) + "V > " + String(reactivation_threshold, 3) + "V (Vmin) - Sistema rispetta isteresi");
            }
        }
    }
}

void SupercapCharger::handlePreChargingMinState() {
    // *** CONTROLLO SICUREZZA GLOBALE PRIORITARIO ***
    if (!isSystemSafeToOperate()) {
        Serial.println("🔑 SICUREZZA: handlePreChargingMinState() BLOCCATO - CHIAVE OFF");
        
        // *** DEBUG CRITICO: MOSTRA PERCHÉ LA CHIAVE È OFF ***
        Serial.println("🚨 PROBLEMA PRECARICA: Il controllo chiave sta bloccando la batteria!");
        Serial.println("   - checkSystemEnableCondition() ritorna FALSE");
        Serial.println("   - PIN_ON_BATT viene forzato a LOW da isSystemSafeToOperate()");
        Serial.println("   - La precarica NON può funzionare con chiave OFF");
        Serial.println("   - SOLUZIONE: Verifica hardware chiave su PIN_ADC_KEY o disabilita controllo");
        
        return;
    }
    
    VERBOSE_LOG("🔋 PRE-CARICA: Tensione=" + String(_status.supercap_voltage, 2) + "V, Target=" + String(_config.precharge_voltage, 2) + "V");
    
    // *** LOGICA SEMPLIFICATA: CARICA CONTINUA DA BATTERIA ***
    debugLog("🔋 PRECARICA BATTERIA: Carica continua fino a " + String(_config.precharge_voltage, 1) + "V");
    
    // *** STEP 1: ASSICURATI CHE LA BATTERIA SIA SEMPRE ATTIVA ***
    // CONTROLLO HARDWARE DIRETTO: verifica se PIN_ON_BATT è effettivamente HIGH
    bool pin_batt_is_high = digitalRead(PIN_ON_BATT);
    
    if (!_status.battery_enabled || !pin_batt_is_high) {
        debugLog("🔋 ATTIVAZIONE BATTERIA per precarica continua");
        debugLog("   - Status battery_enabled: " + String(_status.battery_enabled ? "true" : "false"));
        debugLog("   - PIN_ON_BATT hardware: " + String(pin_batt_is_high ? "HIGH" : "LOW"));
        
        // FORZATURA ESPLICITA: abilita batteria e verifica hardware
        enableBatteryCharging();
        
        // VERIFICA IMMEDIATA: controlla se il PIN è stato effettivamente impostato
        delay(50); // Piccola attesa per stabilizzazione hardware
        bool pin_after_enable = digitalRead(PIN_ON_BATT);
        debugLog("   - PIN_ON_BATT dopo enableBatteryCharging(): " + String(pin_after_enable ? "HIGH" : "LOW"));
        
        if (!pin_after_enable) {
            debugLog("❌ ERRORE HARDWARE: PIN_ON_BATT non si attiva! Possibile problema circuito batteria");
            debugLog("   - Verificare collegamento hardware del circuito di controllo batteria");
            debugLog("   - Il relè/switch della batteria potrebbe essere danneggiato");
        }
    }
    
    // *** STEP 2: CONTROLLI OGNI 2 SECONDI - OTTIMIZZATO PER PRECARICA RAPIDA ***
    static unsigned long last_check = 0;
    if (millis() - last_check < 2000) { // Ridotto da 10s a 2s per precarica più efficiente
        return; // Aspetta 2 secondi tra i controlli
    }
    last_check = millis();
    
    debugLog("📊 CONTROLLO PRECARICA (ogni 2s - ottimizzato):");
    debugLog("   - Supercap: " + String(_status.supercap_voltage, 3) + "V");
    debugLog("   - Target precarica: " + String(_config.precharge_voltage, 1) + "V");
    debugLog("   - Battery: " + String(_status.battery_voltage, 2) + "V");
    debugLog("   - Corrente: " + String(_status.charge_current, 2) + "A");
    debugLog("   - PIN_ON_BATT: " + String(digitalRead(PIN_ON_BATT) ? "HIGH" : "LOW"));
    
    // *** CONTROLLO CRITICO: VERIFICA CHE LA BATTERIA SIA ANCORA ATTIVA ***
    if (!digitalRead(PIN_ON_BATT)) {
        debugLog("🚨 ERRORE PRECARICA: PIN_ON_BATT è LOW durante precarica!");
        debugLog("   Possibili cause:");
        debugLog("   1. Altra funzione ha disattivato la batteria");
        debugLog("   2. Problema hardware del circuito di controllo");
        debugLog("   3. Interferenza da parte di letture ADC accurate");
        debugLog("   → RIATTIVAZIONE FORZATA");
        
        // Riattivazione immediata
        digitalWrite(PIN_ON_BATT, HIGH);
        _status.battery_enabled = true;
        _status.active_source = SOURCE_BATTERY;
        delay(100); // Stabilizzazione
        
        debugLog("   PIN_ON_BATT dopo riattivazione: " + String(digitalRead(PIN_ON_BATT) ? "HIGH" : "LOW"));
    }
    
    // *** STEP 3: VERIFICA SE PRECARICA È COMPLETATA ***
    if (_status.supercap_voltage >= _config.precharge_voltage) {
        debugLog("✅ PRECARICA COMPLETATA: " + String(_status.supercap_voltage, 3) + "V >= " + String(_config.precharge_voltage, 1) + "V");
        debugLog("🔄 PASSAGGIO A CARICA DC/DC PROGRESSIVA");
            changeState(CHARGER_CHARGING_DC_PROGRESSIVE);
            return;
        }
        
    // *** STEP 4: VERIFICA PROTEZIONI ***
    if (_status.battery_voltage < _config.min_battery_voltage) {
        debugLog("❌ BATTERIA SCARICA: " + String(_status.battery_voltage, 2) + "V < " + String(_config.min_battery_voltage, 1) + "V");
        activateProtection(ERROR_UNDERVOLTAGE_BATTERY);
            return;
        }
        
    // *** STEP 5: CONTINUA PRECARICA ***
    debugLog("🔄 PRECARICA IN CORSO: " + String(_status.supercap_voltage, 3) + "V → " + String(_config.precharge_voltage, 1) + "V");
    debugLog("   Progresso: " + String((_status.supercap_voltage / _config.precharge_voltage) * 100.0f, 1) + "%");
}

void SupercapCharger::handleChargingDCProgressiveState() {
    Serial.println("🚀🚀🚀 HANDLECHARGINGDCPROGRESSIVESTATE CHIAMATA! 🚀🚀🚀");
    
    // *** CONTROLLO SICUREZZA GLOBALE PRIORITARIO ***
    if (!isSystemSafeToOperate()) {
        Serial.println("🔑 SICUREZZA: handleChargingDCProgressiveState() BLOCCATO - CHIAVE OFF");
        return;
    }
    
    Serial.println("✅ SICUREZZA OK - PROCEDO CON LOGICA DC PROGRESSIVO");
    
    VERBOSE_LOG("📶 DC PROGRESSIVO: Tensione=" + String(_status.supercap_voltage, 2) + "V, Target=" + String(_config.target_voltage, 2) + "V");
    
    static unsigned long last_safety_check = 0;
    static unsigned long charge_session_start = 0;
    static bool dcdc_initialized = false;
    static unsigned long last_state_entry = 0;
    static float target_voltage_with_hysteresis = 0.0f;
    
    unsigned long current_time = millis();
    float target_voltage = _config.target_voltage; // Target dinamico
    
    // *** TRUCCO NAUTICO: USA TARGET RIDOTTO PER EVITARE OVERSHOOT ***
    // Il target è Vmax - 450mV per sicurezza nautica!
    target_voltage_with_hysteresis = target_voltage - 0.40f; // TRUCCO NAUTICO: -400mV (unificato con selectOptimalSource)
    
    debugLog("🚢 TARGET NAUTICO: " + String(target_voltage_with_hysteresis, 3) + "V (Vmax - 450mV)");
    debugLog("   VMAX REALE: " + String(target_voltage, 3) + "V, TARGET EFFETTIVO: " + String(target_voltage_with_hysteresis, 3) + "V");
    debugLog("   ISTERESI: Carica fino a " + String(target_voltage_with_hysteresis, 3) + "V, riattiva sotto " + String(_config.activation_voltage, 3) + "V (Vmin)");
    
    // *** CONTROLLO SICUREZZA CONTINUO OGNI 200MS - SOLO DOPO INIZIALIZZAZIONE ***
    Serial.println("🔍 CONTROLLO CONDIZIONE SICUREZZA:");
    Serial.println("   dcdc_initialized: " + String(dcdc_initialized ? "TRUE" : "FALSE"));
    Serial.println("   current_time - last_safety_check: " + String(current_time - last_safety_check));
    Serial.println("   Condizione >= 200: " + String((current_time - last_safety_check) >= 200 ? "TRUE" : "FALSE"));
    Serial.println("   CONDIZIONE FINALE: " + String((dcdc_initialized && current_time - last_safety_check >= 200) ? "TRUE (ESEGUE)" : "FALSE (SALTA)"));
    
    if (dcdc_initialized && current_time - last_safety_check >= 200) { // Solo se DC/DC già inizializzato
        Serial.println("🚨 ENTRANDO NEL CONTROLLO SICUREZZA!");
        last_safety_check = current_time;
        
        // Lettura veloce tensione sotto carico
        ADCManager::ADCValues quick_adc = ADCManager::readAllChannels(true);
        float loaded_voltage = quick_adc.voltage[3];
        
        float completion_percentage = (loaded_voltage / target_voltage) * 100.0f;
        
        // *** 🚢 TRUCCO NAUTICO: COMPLETAMENTO ANTICIPATO DINAMICO ***
        // Per applicazioni nautiche: fermati a Vmax-150mV per stacco rapido
        float nautical_offset = 0.3f; // 300mV prima del target configurato - Permette raggiungimento quasi completo
        float nautical_early_completion = target_voltage - nautical_offset; // Dinamico da EEPROM
        
        // *** DEBUG LOG CONTINUO TRUCCO NAUTICO (OGNI 2 SECONDI) ***
        static unsigned long last_debug_log = 0;
        if (current_time - last_debug_log >= 2000) { // Debug ogni 2 secondi per non intasare
            last_debug_log = current_time;
            Serial.println("🔍 DEBUG TRUCCO NAUTICO (ogni 200ms, log ogni 2s):");
            Serial.println("   Tensione sotto carico: " + String(loaded_voltage, 3) + "V");
            Serial.println("   Target EEPROM: " + String(target_voltage, 3) + "V");
            Serial.println("   Soglia nautica: " + String(nautical_early_completion, 3) + "V");
            Serial.println("   Offset: -" + String(nautical_offset * 1000, 0) + "mV");
            Serial.println("   Test: " + String(loaded_voltage, 3) + " >= " + String(nautical_early_completion, 3) + " ? " + String(loaded_voltage >= nautical_early_completion ? "SÌ" : "NO"));
        }
        
        if (loaded_voltage >= nautical_early_completion) {
                         Serial.println("🚢 === TRUCCO NAUTICO RILEVATO ===");
             Serial.println("   Tensione sotto carico: " + String(loaded_voltage, 3) + "V");
             Serial.println("   Soglia nautica: " + String(nautical_early_completion, 3) + "V");
             Serial.println("   Target EEPROM: " + String(target_voltage, 3) + "V");
             Serial.println("   🎯 OFFSET DINAMICO: -" + String(nautical_offset * 1000, 0) + "mV dal target configurato");
            
            // *** VERIFICA CRITICA: CONTROLLA TENSIONE REALE SUPERCAP SENZA CARICO ***
            Serial.println("🔍 VERIFICA CRITICA: Controllo tensione reale supercap senza carico...");
            
            // Spegni temporaneamente tutto per lettura precisa
            bool dcdc_was_enabled = _status.dcdc_enabled;
            bool battery_was_enabled = _status.battery_enabled;
            bool solar_was_enabled = _status.solar_enabled;
            
            disableAllSources();
            delay(200); // Attesa stabilizzazione (ridotta da 500ms a 200ms)
            
            // *** FIX CRITICO: USA LETTURA STABILIZZATA COME NELL'ADC MANAGER ***
            // PROBLEMA: La lettura singola qui non è affidabile
            // SOLUZIONE: Usa stesso metodo che funziona altrove - scarta prima lettura
            
            Serial.println("🔬 LETTURA STABILIZZATA: Scarto prima lettura corrotta...");
            
            // Prima lettura (scartata) - necessaria per stabilizzazione circuito
            ADCManager::readAllChannels(true);
            delay(100); // Attesa stabilizzazione aggiuntiva
            
            // Seconda lettura stabilizzata (quella affidabile)
            ADCManager::ADCValues real_adc = ADCManager::readAllChannels(true);
            float real_supercap_voltage = real_adc.voltage[3];
            
            Serial.println("📊 LETTURA STABILIZZATA COMPLETATA:");
            Serial.println("   RAW ADC[3]: " + String(real_adc.raw[3]));
            Serial.println("   Tensione convertita: " + String(real_supercap_voltage, 3) + "V");
            
            _status.supercap_voltage = real_supercap_voltage;
            
            Serial.println("📊 RISULTATO VERIFICA:");
            Serial.println("   DC/DC (sotto carico): " + String(loaded_voltage, 3) + "V");
            Serial.println("   Supercap (reale): " + String(real_supercap_voltage, 3) + "V");
            Serial.println("   GAP: " + String((loaded_voltage - real_supercap_voltage) * 1000, 0) + "mV");
            Serial.println("   Soglia nautica: " + String(nautical_early_completion, 3) + "V");
            
            // *** CONTROLLO SE SUPERCAP HA DAVVERO RAGGIUNTO LA SOGLIA ***
            float nautical_tolerance = 0.1f; // 100mV di tolleranza per trucco nautico
            bool supercap_ready = (real_supercap_voltage >= (nautical_early_completion - nautical_tolerance));
            
            Serial.println("🔬 TEST COMPLETAMENTO:");
            Serial.println("   Test: " + String(real_supercap_voltage, 3) + "V >= " + String(nautical_early_completion - nautical_tolerance, 3) + "V");
            Serial.println("   Risultato: " + String(supercap_ready ? "SUPERCAP PRONTO" : "SUPERCAP NON PRONTO"));
            
            if (supercap_ready) {
                // *** SUPERCAP HA DAVVERO RAGGIUNTO LA SOGLIA NAUTICA ***
                Serial.println("✅ === TRUCCO NAUTICO ATTIVATO ===");
                Serial.println("   Supercap reale: " + String(real_supercap_voltage, 3) + "V >= soglia " + String(nautical_early_completion - nautical_tolerance, 3) + "V");
                Serial.println("   ⚡ RISULTATO: DC/DC si riposa, nessun overshoot, riavvio rapido");
                
                debugLog("🚢 TRUCCO NAUTICO: Completamento anticipato confermato!");
                debugLog("   Supercap reale: " + String(real_supercap_voltage, 3) + "V >= " + String(nautical_early_completion - nautical_tolerance, 3) + "V");
                debugLog("   Offset: -" + String(nautical_offset * 1000, 0) + "mV da target " + String(target_voltage, 3) + "V");
                debugLog("🛑 PASSAGGIO A MANTENIMENTO NAUTICO CONFERMATO");
                
                // *** IMPOSTA FLAG PRIMA DEL PASSAGGIO ***
                _status.vmax_reached_flag = true;
                _status.charging_allowed = false;
                
                debugLog("🚨 FLAG ISTERESI IMPOSTATI AL TRUCCO NAUTICO:");
                debugLog("   vmax_reached_flag = TRUE, charging_allowed = FALSE");
                
                // Passa al mantenimento
                changeState(CHARGER_MAINTAINING);
                return;
                
            } else {
                // *** SUPERCAP NON HA ANCORA RAGGIUNTO LA SOGLIA NAUTICA ***
                Serial.println("⏳ === ATTESA SUPERCAP ===");
                Serial.println("   Supercap reale: " + String(real_supercap_voltage, 3) + "V < soglia " + String(nautical_early_completion - nautical_tolerance, 3) + "V");
                Serial.println("   GAP da colmare: " + String((nautical_early_completion - nautical_tolerance - real_supercap_voltage) * 1000, 0) + "mV");
                Serial.println("   🔄 CONTINUA CARICA: DC/DC mantiene tensione finché supercap non raggiunge soglia");
                
                debugLog("⏳ TRUCCO NAUTICO: Attesa supercap");
                debugLog("   Supercap " + String(real_supercap_voltage, 3) + "V < soglia " + String(nautical_early_completion - nautical_tolerance, 3) + "V");
                debugLog("   GAP: " + String((nautical_early_completion - nautical_tolerance - real_supercap_voltage) * 1000, 0) + "mV da colmare");
                debugLog("🔄 CONTINUA CARICA: Aspetto che supercap raggiunga soglia nautica");
                
                // *** RIPRISTINA FONTI ATTIVE ***
                // Riattiva le fonti che erano attive prima della verifica
                if (dcdc_was_enabled) {
                    digitalWrite(PIN_ON_DC, HIGH);
                    _status.dcdc_enabled = true;
                    _status.active_source = SOURCE_DC_CONV;
                    Serial.println("🔄 DC/DC riattivato per continuare carica");
                }
                if (battery_was_enabled) {
                    digitalWrite(PIN_ON_BATT, HIGH);
                    _status.battery_enabled = true;
                }
                if (solar_was_enabled) {
                    digitalWrite(PIN_ON_SOLAR, LOW);
                    _status.solar_enabled = true;
                }
                
                // *** ATTESA ESTESA PRIMA DEL PROSSIMO CONTROLLO ***
                // NON RESETTARE IL TIMER - MANTIENI LA PROGRESSIONE TEMPORALE
                // charge_session_start = current_time + 4000; // DISABILITATO - causava loop infinito
                Serial.println("⏱️ TIMER NON RESETTATO - Mantiene progressione per incremento");
                
                debugLog("⏱️ PROSSIMO CONTROLLO: 5 secondi (attesa supercap)");
                return; // *** CONTINUA LA CARICA ***
            }
        }
        
        // *** TRUCCO NAUTICO: NON PASSARE DIRETTAMENTE A MAINTAINING ***
        if (loaded_voltage >= target_voltage_with_hysteresis) {
            debugLog("🎯 TARGET NAUTICO RAGGIUNTO:");
            debugLog("   Tensione sotto carico: " + String(loaded_voltage, 3) + "V");
            debugLog("   Target nautico: " + String(target_voltage_with_hysteresis, 3) + "V");
            debugLog("   Target reale: " + String(target_voltage, 3) + "V");
            debugLog("   Completamento: " + String(completion_percentage, 1) + "%");
            debugLog("🚢 TRUCCO NAUTICO: Lascio che updateChargingStrategy() gestisca SOURCE_NONE");
            
            // *** NON IMPOSTARE I FLAG ISTERESI QUI ***
            // Devono essere impostati solo DOPO il passaggio tramite updateChargingStrategy()
            debugLog("⚠️ FLAG ISTERESI NON IMPOSTATI: Permettere a updateChargingStrategy() di processare SOURCE_NONE");
            debugLog("   💡 La transizione a MAINTAINING avverrà tramite trucco nautico");
            debugLog("   🔧 I flag isteresi verranno impostati in changeState(CHARGER_MAINTAINING)");
            
            // *** NON CHIAMARE changeState() QUI - LASCIA CHE LO FACCIA updateChargingStrategy() ***
            debugLog("🚢 TRUCCO NAUTICO ATTIVATO: Aspetto che selectOptimalSource() ritorni SOURCE_NONE");
            debugLog("   ➡️ Prossimo ciclo: updateChargingStrategy() processerà SOURCE_NONE → MAINTAINING");
            return; // Esce dalla funzione, ma rimane in CHARGER_CHARGING_DC_PROGRESSIVE per un ciclo
        }
        
        // *** GESTIONE CONTINUA DC/DC E CONTROLLO CORRENTE OTTIMIZZATO ***
        
        // 1. Assicura che DC/DC sia sempre attivo durante la carica
        if (!_status.dcdc_enabled) {
            debugLog("🔄 RIATTIVAZIONE AUTOMATICA DC/DC per carica continua");
            // *** PRESERVA PROGRESSIONE: Usa il valore più alto tra tensione corrente e supercap+0.5V ***
            float safe_start_voltage = _status.supercap_voltage + 0.5f; // +500mV dal supercap
            float current_progression = _status.converter_voltage; // Progressione attuale
            float reactivation_voltage = max(safe_start_voltage, current_progression);
            
            debugLog("🛡️ PRESERVAZIONE PROGRESSIONE:");
            debugLog("   Supercap + 0.5V: " + String(safe_start_voltage, 3) + "V");
            debugLog("   Progressione attuale: " + String(current_progression, 3) + "V");
            debugLog("   Riattivazione a: " + String(reactivation_voltage, 3) + "V (il più alto)");
            
            enableDCDCCharging(reactivation_voltage);
        }
        
        // 2. Controllo corrente con soglie rilassate per carica continua
        float current_ampere = ADCManager::readCurrentAmpere();
        float current_threshold = _config.max_charge_current * 0.8f; // Aumentato a 80% (era 60%)
        
        if (current_ampere > current_threshold) {
            debugLog("⚠️ CORRENTE ALTA: " + String(current_ampere, 2) + "A > " + String(current_threshold, 1) + "A");
            
            if (_status.dcdc_enabled) {
                // Riduzione più piccola per mantenere carica continua
                float reduction_voltage = target_voltage * 0.005f; // 0.5% del target (era 1%)
                float reduced_voltage = _status.converter_voltage - reduction_voltage;
                
                // Margine minimo più piccolo per continuità
                float min_margin = target_voltage * 0.002f; // 0.2% del target (era 0.3%)
                float min_allowed = _status.supercap_voltage + min_margin;
                
                reduced_voltage = max(reduced_voltage, min_allowed);
                reduced_voltage = max(reduced_voltage, _config.dcdc_min_voltage);
                
                // *** DISABILITATO PER EVITARE CONFLITTO CON INCREMENTO PROGRESSIVO ***
                // updateDCDCVoltageGradually(reduced_voltage); // CAUSA OSCILLAZIONE 8V-8.2V
                debugLog("⚠️ CORRENTE ALTA: riduzione DISABILITATA per mantenere progressione lineare");
                debugLog("🔧 PROGRESSIONE LINEARE PRIORITARIA: evita conflitto con incremento automatico");
            }
        } else {
            // 3. Incremento automatico tensione se corrente è bassa
            if (current_ampere < current_threshold * 0.5f && _status.dcdc_enabled) { // Se corrente < 40% max
                float increase_voltage = target_voltage * 0.003f; // +0.3% del target
                float increased_voltage = _status.converter_voltage + increase_voltage;
                
                // Limite massimo: non superare mai 98% del target
                float max_allowed = target_voltage * 0.98f;
                increased_voltage = min(increased_voltage, max_allowed);
                
                if (increased_voltage > _status.converter_voltage + 0.01f) { // Solo se aumento > 10mV
                    updateDCDCVoltageGradually(increased_voltage);
                    debugLog("📈 INCREMENTO AUTOMATICO: +" + String(increase_voltage * 1000, 0) + "mV (corrente bassa " + String(current_ampere, 2) + "A)");
                }
            }
        }
    }
    
    // *** RESET INIZIALIZZAZIONE SOLO AL PRIMO NUOVO INGRESSO ***
        if (last_state_entry != _status.state_start_time) {
            debugLog("🔄 NUOVO INGRESSO IN CHARGING_DC_PROGRESSIVE");
            debugLog("   Target attuale: " + String(target_voltage, 3) + "V");
            dcdc_initialized = false;
            last_state_entry = _status.state_start_time;
            charge_session_start = 0;
        Serial.println("🔄 RESET UNICO: dcdc_initialized = FALSE solo al primo ingresso");
    }
    
    // *** DEBUG CRITICO: STATO INIZIALIZZAZIONE ***
    Serial.println("🔧 DEBUG CRITICO VARIABILI:");
    Serial.println("   dcdc_initialized: " + String(dcdc_initialized ? "TRUE" : "FALSE"));
    Serial.println("   charge_session_start: " + String(charge_session_start));
    Serial.println("   current_time: " + String(current_time));
    Serial.println("   last_safety_check: " + String(last_safety_check));
    
    // *** INIZIALIZZAZIONE DC/DC PROPORZIONALE ***
    if (!dcdc_initialized) {
        debugLog("🚀 INIZIALIZZAZIONE DC/DC PROPORZIONALE");
        
        // Lettura tensione reale
        disableAllSources();
        delay(150);
        
        ADCManager::ADCValues real_adc = ADCManager::readAllChannels(true);
        float real_supercap_voltage = real_adc.voltage[3];
        
        // *** CALCOLO TENSIONE PARTENZA PROPORZIONALE ***
        float completion_percentage = (real_supercap_voltage / target_voltage) * 100.0f;
        float distance_percentage = ((target_voltage - real_supercap_voltage) / target_voltage) * 100.0f;
        
        debugLog("📊 ANALISI PROPORZIONALE:");
        debugLog("   Supercap reale: " + String(real_supercap_voltage, 3) + "V");
        debugLog("   Target: " + String(target_voltage, 3) + "V");
        debugLog("   Completamento: " + String(completion_percentage, 1) + "%");
        debugLog("   Distanza: " + String(distance_percentage, 1) + "% del target");
        
        // *** PARTENZA INTELLIGENTE A TRE FASI ***
        float smart_start_voltage;
        const float DCDC_FIXED_PHASE_END = 8.0f;  // Fine fase DC/DC fisso
        
        if (real_supercap_voltage < DCDC_FIXED_PHASE_END) {
            // *** FASE INTERMEDIA (1.6V-8V): DC/DC FISSO A 8V ***
            // DC/DC ha minimo tecnico di 8V, gap controllato disabilitato
            smart_start_voltage = DCDC_FIXED_PHASE_END; // 8V fisso
            debugLog("🔧 FASE INTERMEDIA: DC/DC fisso a " + String(smart_start_voltage, 1) + "V (supercap " + String(real_supercap_voltage, 3) + "V)");
            debugLog("   📛 STRATEGIA: DC/DC fisso a 8V, attesa supercap a 8V (gap controllato disabilitato)");
        } else {
            // *** FASE PROGRESSIVA (≥8V): DC/DC PROGRESSIVO ***
            // Supercap già carico: avvia da supercap + 0.2V per continuità lineare
            smart_start_voltage = real_supercap_voltage + 0.2f;
            debugLog("📈 INIZIALIZZAZIONE CONTINUA: " + String(smart_start_voltage, 3) + "V (supercap + 0.2V)");
        }
        
        debugLog("   Supercap reale: " + String(real_supercap_voltage, 3) + "V");
        debugLog("   Target: " + String(target_voltage, 3) + "V");
        debugLog("   🎯 STRATEGIA: Avvio intelligente → step 0.2V lineari → target");
        debugLog("   🔧 LINEARITÀ ADATTIVA: Continua da dove era rimasto");
    
    // *** RAMPA DI CORRENTE PROGRESSIVA PER PROTEGGERE IL DIODO ***
    float initial_current = calculateProgressiveCurrent(real_supercap_voltage, smart_start_voltage);
    debugLog("🔋 RAMPA CORRENTE PROGRESSIVA:");
    debugLog("   Gap iniziale: " + String(smart_start_voltage - real_supercap_voltage, 1) + "V");
    debugLog("   Corrente iniziale sicura: " + String(initial_current, 1) + "A (protezione diodo)");
    
    // Imposta la corrente progressiva prima di abilitare il DC/DC
    if (_mcp_manager && !_mcp_manager->setOverCurrentProtection(initial_current)) {
        debugLog("❌ ERRORE: Impossibile impostare corrente progressiva " + String(initial_current, 1) + "A");
        changeState(CHARGER_ERROR);
        return;
    }
    
    if (enableDCDCCharging(smart_start_voltage)) {
        debugLog("✅ DC/DC inizializzato proporzionalmente con corrente progressiva " + String(initial_current, 1) + "A");
        dcdc_initialized = true;
        charge_session_start = current_time;
        Serial.println("⚡ TIMER IMPOSTATO ALLA PRIMA INIZIALIZZAZIONE: " + String(charge_session_start));
        } else {
            debugLog("❌ ERRORE inizializzazione DC/DC");
            changeState(CHARGER_ERROR);
            return;
        }
    }
    
    // *** CARICA CONTINUA SENZA STACCHI - LETTURA FREQUENTE SICURA ***
    unsigned long charge_duration = current_time - charge_session_start;
    const unsigned long CONTINUOUS_CHECK_INTERVAL = 4000; // Controllo ogni 4000ms (4 secondi) - RIDUCE RIPPLE DA DISCONNESSIONI
    
    Serial.println("⏰ CONTROLLO TIMING CRITICO:");
    Serial.println("   current_time: " + String(current_time));
    Serial.println("   charge_session_start: " + String(charge_session_start));
    Serial.println("   charge_duration: " + String(charge_duration));
    Serial.println("   CONTINUOUS_CHECK_INTERVAL: " + String(CONTINUOUS_CHECK_INTERVAL));
    Serial.println("   Test: " + String(charge_duration) + " < " + String(CONTINUOUS_CHECK_INTERVAL) + " ? " + String(charge_duration < CONTINUOUS_CHECK_INTERVAL ? "TRUE (RETURN)" : "FALSE (PROCEDE)"));
    
    if (charge_duration < CONTINUOUS_CHECK_INTERVAL) {
        Serial.println("⏳ RETURN: Attesa timing - nessun incremento ancora");
        return; // Carica continua senza interruzioni
    }
    
    Serial.println("🚀 TIMING OK: PROCEDO CON LOGICA DI INCREMENTO!");
    
    // *** LETTURA CONTINUA - CARICA 100% SENZA INTERRUZIONI ***
    Serial.println("⏱️ CONTROLLO CONTINUO - Aggiustamento tensione ogni 1s con FEEDBACK INTELLIGENTE");
    
    // *** LETTURA VELOCE PER FEEDBACK CONTINUO ***
    // Usa lettura veloce sotto carico per non interrompere la carica
    Serial.println("🔧 CHIAMATA getSupercapVoltageForDecision(FINE_TUNING)...");
    float continuous_voltage = getSupercapVoltageForDecision(FINE_TUNING);
    Serial.println("✅ VALORE RITORNATO: " + String(continuous_voltage, 3) + "V");
    _status.supercap_voltage = continuous_voltage;
    
    float completion_percentage = (continuous_voltage / target_voltage) * 100.0f;
    float distance_to_hysteresis_target = target_voltage_with_hysteresis - continuous_voltage;
    
    Serial.println("📊 CONTROLLO CARICA CONTINUA:");
    Serial.println("   Tensione supercap: " + String(continuous_voltage, 3) + "V (lettura continua)");
    Serial.println("   Target isteresi: " + String(target_voltage_with_hysteresis, 3) + "V");
    Serial.println("   Completamento: " + String(completion_percentage, 1) + "%");
    Serial.println("   Distanza: " + String(distance_to_hysteresis_target * 1000, 0) + "mV");
    
    // *** LOG CRITICO BLOCCO 13.5V ***
    static float last_supercap_voltage = 0.0f;
    static unsigned long last_progress_time = 0;
    static int stagnation_count = 0;
    
    float voltage_change = abs(continuous_voltage - last_supercap_voltage);
    if (voltage_change < 0.05f) { // Cambio < 50mV = stagnazione
        stagnation_count++;
        Serial.println("🚨 STAGNAZIONE RILEVATA #" + String(stagnation_count) + ":");
        Serial.println("   Cambio tensione: " + String(voltage_change * 1000, 0) + "mV < 50mV");
        Serial.println("   Tempo dall'ultimo progresso: " + String((millis() - last_progress_time) / 1000) + "s");
        Serial.println("   DC/DC: " + String(_status.converter_voltage, 3) + "V vs Supercap: " + String(continuous_voltage, 3) + "V");
        Serial.println("   GAP FISSO: " + String((_status.converter_voltage - continuous_voltage) * 1000, 0) + "mV");
        Serial.println("   POSSIBILE CAUSA: Saturazione capacità o limite fisico raggiunto");
    } else {
        if (stagnation_count > 0) {
            Serial.println("✅ PROGRESSO RIPRESO: Cambio " + String(voltage_change * 1000, 0) + "mV");
        }
        stagnation_count = 0;
        last_progress_time = millis();
    }
    last_supercap_voltage = continuous_voltage;
    
    // *** CALCOLO DINAMICO CAPACITÀ (UNA VOLTA PER CICLO) ***
    if (!_status.capacitance_estimated_this_cycle && dcdc_initialized && charge_duration > 10000) {
        // Esegui stima solo se:
        // 1. Non è già stata fatta in questo ciclo
        // 2. DC/DC è inizializzato e stabile
        // 3. Sono passati almeno 10 secondi dall'inizio carica
        
        float current_ampere = ADCManager::readCurrentAmpere();
        static float last_current = 0.0f;
        static unsigned long stable_current_start = 0;
        static bool current_is_stable = false;
        
        // Verifica stabilità corrente
        float current_variation = abs(current_ampere - last_current);
        if (current_variation < 0.5f && current_ampere > 1.0f) { // Variazione < 0.5A e corrente > 1A
            if (!current_is_stable) {
                stable_current_start = current_time;
                current_is_stable = true;
                Serial.println("🔋 CORRENTE STABILIZZATA: Inizio misurazione capacità");
            }
            
            // Se corrente è stabile da almeno 5 secondi, calcola capacità
            if (current_time - stable_current_start >= 5000) {
                static float start_voltage_for_calc = 0.0f;
                static unsigned long calc_start_time = 0;
                
                if (start_voltage_for_calc == 0.0f) {
                    // Prima misurazione - salva condizioni iniziali
                    start_voltage_for_calc = continuous_voltage;
                    calc_start_time = current_time;
                    Serial.println("📊 INIZIO CALCOLO CAPACITÀ:");
                    Serial.println("   Tensione iniziale: " + String(start_voltage_for_calc, 3) + "V");
                    Serial.println("   Corrente stabile: " + String(current_ampere, 2) + "A");
                } else if (current_time - calc_start_time >= 3000) {
                    // Dopo 3 secondi di misura, calcola capacità
                    float end_voltage_for_calc = continuous_voltage;
                    float delta_voltage = end_voltage_for_calc - start_voltage_for_calc;
                    float delta_time = (current_time - calc_start_time) / 1000.0f; // secondi
                    
                    if (delta_voltage > 0.1f) { // Solo se c'è stato un aumento significativo
                        // Formula: C = I * Δt / ΔV
                        float estimated_capacitance = current_ampere * delta_time / delta_voltage;
                        
                        Serial.println("🧮 CALCOLO CAPACITÀ COMPLETATO:");
                        Serial.println("   Corrente media: " + String(current_ampere, 2) + "A");
                        Serial.println("   Tempo: " + String(delta_time, 1) + "s");
                        Serial.println("   ΔV: " + String(delta_voltage, 3) + "V");
                        Serial.println("   Capacità stimata: " + String(estimated_capacitance, 1) + "F");
                        
                        // Salva il risultato
                        _status.last_estimated_capacity_F = estimated_capacitance;
                        _status.capacitance_estimated_this_cycle = true;
                        
                        debugLog("📊 CAPACITÀ DINAMICA: " + String(estimated_capacitance, 1) + "F calcolata dal comportamento reale");
                    }
                    
                    // Reset variabili per prossimo ciclo
                    start_voltage_for_calc = 0.0f;
                    calc_start_time = 0;
                }
            }
        } else {
            // Corrente non stabile - reset
            current_is_stable = false;
            stable_current_start = 0;
        }
        
        last_current = current_ampere;
    }
    
    // *** LOGICA INTERRUTTORE SEMPLICE: SOGLIA PRECISA SENZA TOLLERANZE ***
    // Come un interruttore: raggiunto Vmax-threshold → STACCA, raggiunto Vmin → RIACCENDI
    bool reached_vmax_threshold = (continuous_voltage >= target_voltage_with_hysteresis);
    
    Serial.println("🔍 TEST INTERRUTTORE NAUTICO (SOGLIA PRECISA):");
    Serial.println("   Supercap attuale: " + String(continuous_voltage, 3) + "V");
    Serial.println("   Soglia Vmax-450mV: " + String(target_voltage_with_hysteresis, 3) + "V");
    Serial.println("   Test: " + String(continuous_voltage, 3) + "V >= " + String(target_voltage_with_hysteresis, 3) + "V ? " + String(reached_vmax_threshold ? "TRUE (STACCA)" : "FALSE (CONTINUA)"));
    
    if (reached_vmax_threshold) {
        Serial.println("🎯 SOGLIA NAUTICA RAGGIUNTA - INTERRUTTORE SCATTA!");
        Serial.println("   ✅ Supercap: " + String(continuous_voltage, 3) + "V >= Soglia: " + String(target_voltage_with_hysteresis, 3) + "V");
        Serial.println("   🛑 STACCO TUTTO immediatamente (come interruttore)");
        Serial.println("   ⏳ Attenderò che scenda a Vmin: " + String(_config.activation_voltage, 3) + "V per ripartire");
        
        // *** IMPOSTA FLAG ISTERESI PER SISTEMA NAUTICO ***
        _status.vmax_reached_flag = true;
        _status.charging_allowed = false;
        _status.converter_voltage = 0.0f; // Reset per prossimo ciclo
        
        Serial.println("   🏳️ FLAG ISTERESI IMPOSTATI:");
        Serial.println("     vmax_reached_flag: TRUE");
        Serial.println("     charging_allowed: FALSE");
        Serial.println("     converter_voltage: RESET (0.0V)");
        
        changeState(CHARGER_MAINTAINING);
        return;
    }
    
    // *** CONTROLLO FEEDBACK CRITICO: VERIFICA SE SUPERCAP HA RAGGIUNTO DC/DC ***
    Serial.println("🔍 DEBUG PRIMA CONTROLLO GAP: _status.converter_voltage = " + String(_status.converter_voltage, 3) + "V");
    float dcdc_voltage = _status.converter_voltage;
    float supercap_to_dcdc_gap = dcdc_voltage - continuous_voltage;
    
    Serial.println("🔍 CONTROLLO FEEDBACK CRITICO:");
    Serial.println("   DC/DC impostato: " + String(dcdc_voltage, 3) + "V");
    Serial.println("   Supercap reale: " + String(continuous_voltage, 3) + "V");
    Serial.println("   GAP: " + String(supercap_to_dcdc_gap * 1000, 0) + "mV");
    
    // *** LOG CRITICO CORRENTE E ENERGIA ***
    float current_ampere = ADCManager::readCurrentAmpere();
    float power_transfer = dcdc_voltage * current_ampere;
    Serial.println("🔋 ANALISI TRASFERIMENTO ENERGIA:");
    Serial.println("   Corrente misurata: " + String(current_ampere, 3) + "A");
    Serial.println("   Potenza calcolata: " + String(power_transfer, 3) + "W");
    Serial.println("   Test trasferimento: " + String(current_ampere > 0.1f ? "ATTIVO" : "BLOCCATO/NULLO"));
    if (current_ampere < 0.1f) {
        Serial.println("   ⚠️ PROBLEMA: Corrente troppo bassa per caricare efficacemente!");
        Serial.println("   POSSIBILI CAUSE: Diodo bruciato, Resistenza alta, Saturazione capacità");
    }
    
    // *** CALCOLO DINAMICO CAPACITÀ DURANTE LA CARICA ***
    static unsigned long last_capacitance_calc = 0;
    if (current_ampere > 0.2f && (millis() - last_capacitance_calc > 3000)) { // Ogni 3 secondi con corrente sufficiente
        Serial.println("🔬 TENTATIVO CALCOLO CAPACITÀ:");
        Serial.println("   Corrente: " + String(current_ampere, 3) + "A");
        Serial.println("   Tensione supercap: " + String(continuous_voltage, 3) + "V");
        
        float dynamic_capacitance = estimateSupercapCapacitance();
        Serial.println("   Risultato stima: " + String(dynamic_capacitance, 0) + "F");
        
        if (dynamic_capacitance > 0) {
            _status.last_estimated_capacity_F = dynamic_capacitance;
            if (dynamic_capacitance != _config.capacitance) {
                Serial.println("📊 CAPACITÀ DINAMICA CALCOLATA: " + String(dynamic_capacitance, 0) + "F (da dV/dt)");
            } else {
                Serial.println("📊 CAPACITÀ DA CONFIG: " + String(dynamic_capacitance, 0) + "F (fallback EEPROM)");
            }
        } else {
            Serial.println("❌ CALCOLO CAPACITÀ FALLITO (ritorna 0)");
        }
        last_capacitance_calc = millis();
    }
    
    // *** FIX: GESTIONE GAP NEGATIVO - Se supercap > DC/DC, incrementa DC/DC immediatamente ***
    if (supercap_to_dcdc_gap < -0.05f) { // Gap negativo > 50mV
        Serial.println("⚠️ GAP NEGATIVO: Supercap " + String(continuous_voltage, 3) + "V > DC/DC " + String(dcdc_voltage, 3) + "V");
        Serial.println("🔧 INCREMENTO IMMEDIATO DC/DC per recuperare controllo");
        
        // *** SOLUZIONE BUG: CHIAMATA DIRETTA MCP INVECE DI updateDCDCVoltageGradually ***
        // Il problema era che updateDCDCVoltageGradually limita a step 0.2V
        // Per gap negativo, chiamiamo direttamente MCP senza limitazioni step
        
        float recovery_voltage = continuous_voltage + 0.2f; // Solo +200mV sopra supercap (più conservativo)
        recovery_voltage = min(recovery_voltage, target_voltage - 0.1f);
        
        Serial.println("🔧 CHIAMATA DIRETTA MCP->setOutputVoltageByFormula(" + String(recovery_voltage, 3) + "V) per GAP NEGATIVO...");
        Serial.println("🔍 DEBUG PRE-GAP: _status.converter_voltage = " + String(_status.converter_voltage, 3) + "V");
        
        // *** CHIAMATA DIRETTA MCP SENZA LIMITAZIONI STEP ***
        bool gap_update_result = _mcp_manager->setOutputVoltageByFormula(recovery_voltage);
        
        if (gap_update_result) {
            // *** FIX CRITICO: AGGIORNA E PROTEGGI IL VALORE ***
            _status.converter_voltage = recovery_voltage;
            Serial.println("🔍 DEBUG POST-GAP: _status.converter_voltage = " + String(_status.converter_voltage, 3) + "V");
            Serial.println("✅ DC/DC incrementato DIRETTAMENTE a " + String(_status.converter_voltage, 3) + "V per recuperare controllo");
            Serial.println("🛡️ VALORE PROTETTO: Non sarà sovrascritto da updateDCDCVoltageGradually");
            
            // *** FIX: RESET TIMER E SKIP LOGICA NORMALE PER PERMETTERE STABILIZZAZIONE ***
            charge_session_start = current_time; // Reset timer per nuovo ciclo
            
            // *** PROTEZIONE: Aggiorna il target per evitare conflitti con logica normale ***
            if (recovery_voltage > _status.converter_voltage) {
                Serial.println("🔧 SINCRONIZZAZIONE: Aggiorno anche logica normale per evitare conflitti");
            }
        } else {
            Serial.println("❌ ERRORE: Chiamata diretta MCP fallita per gap negativo");
        }
        
        // *** FIX CRITICO: NON USCIRE, MA BREVE PAUSA E CONTINUA ***
        Serial.println("⏱️ PAUSA STABILIZZAZIONE: 100ms per permettere stabilizzazione gap, poi CONTINUA carica normale");
        delay(100); // Breve pausa per stabilizzazione invece di return
        Serial.println("🔄 CONTINUA LOGICA NORMALE: Gap corretto, riprendo carica progressiva");
        // NON RETURN - continua con la logica normale di incremento
    }
    
    // *** CONTROLLO GAP INTELLIGENTE CON LIVELLI MULTIPLI ***
    float extreme_gap = 10.0f;      // 10V gap estremo - DISCONNESSIONE/GUASTO
    float critical_gap = 4.0f;      // 4V gap critico - PERICOLO assoluto
    float excessive_gap = 2.0f;     // 2V gap eccessivo - RIDUCI DC/DC per sbloccare
    float high_gap = 1.2f;          // 1.2V gap alto - CONTINUA ma monitora
    float optimal_gap = 0.8f;       // 800mV gap ottimale - IDEALE per carica
    
    if (supercap_to_dcdc_gap > extreme_gap && supercap_to_dcdc_gap > 0) {
        Serial.println("🚨🚨🚨 GAP ESTREMO: " + String(supercap_to_dcdc_gap * 1000, 0) + "mV > " + String(extreme_gap * 1000, 0) + "mV 🚨🚨🚨");
        Serial.println("💀 SITUAZIONE CRITICA: Possibile disconnessione supercap o guasto hardware!");
        Serial.println("🔌 DC/DC: " + String(dcdc_voltage, 3) + "V vs Supercap: " + String(continuous_voltage, 3) + "V");
        Serial.println("⚠️ DIAGNOSI PROBABILE:");
        Serial.println("   - Supercap fisicamente scollegati");
        Serial.println("   - Fusibile supercap bruciato");  
        Serial.println("   - Cablaggio supercap interrotto");
        Serial.println("   - Diodo di protezione in cortocircuito");
        Serial.println("🛑 SPEGNIMENTO EMERGENZA: Tutte le fonti OFF immediatamente");
        
        // *** SPEGNIMENTO EMERGENZA TOTALE ***
        disableAllSources();
        
        // *** STATO ERRORE CRITICO ***
        activateProtection(ERROR_OVERVOLTAGE_SUPERCAP);
        
        // *** LOG PERSISTENTE OGNI 30 SECONDI ***
        static unsigned long last_extreme_gap_log = 0;
        if (millis() - last_extreme_gap_log > 30000) {
            Serial.println("🚨 SISTEMA IN EMERGENZA: Gap estremo " + String(supercap_to_dcdc_gap, 1) + "V rilevato");
            Serial.println("🔧 AZIONE RICHIESTA: Verificare fisicamente connessioni supercap");
            Serial.println("🔄 RIAVVIO: Riavviare sistema dopo riparazione hardware");
            last_extreme_gap_log = millis();
        }
        
        return; // *** BLOCCO TOTALE ***
        
    } else if (supercap_to_dcdc_gap > critical_gap && supercap_to_dcdc_gap > 0) {
        Serial.println("🚨 GAP CRITICO: " + String(supercap_to_dcdc_gap * 1000, 0) + "mV > " + String(critical_gap * 1000, 0) + "mV (PERICOLO!)");
        Serial.println("⏱️ ATTESA SICUREZZA: DC/DC troppo avanti, rischio danneggiamento");
        return; // STOP assoluto per sicurezza
        
    } else if (supercap_to_dcdc_gap > excessive_gap && supercap_to_dcdc_gap > 0) {
        Serial.println("🚨 GAP ECCESSIVO: " + String(supercap_to_dcdc_gap * 1000, 0) + "mV > " + String(excessive_gap * 1000, 0) + "mV");
        Serial.println("🔧 CORREZIONE ATTIVA: Riduco DC/DC per sbloccare situazione");
        
        // *** RIDUZIONE ATTIVA DC/DC PER SBLOCCARE IL GAP ***
        float target_gap = optimal_gap; // Riporta a gap ottimale
        float corrected_dcdc = continuous_voltage + target_gap;
        corrected_dcdc = max(corrected_dcdc, continuous_voltage + 0.05f); // Min: supercap + 50mV
        
        Serial.println("🎯 CORREZIONE GAP:");
        Serial.println("   DC/DC attuale: " + String(dcdc_voltage, 3) + "V");
        Serial.println("   DC/DC corretto: " + String(corrected_dcdc, 3) + "V");
        Serial.println("   Gap risultante: " + String((corrected_dcdc - continuous_voltage) * 1000, 0) + "mV");
        
        if (updateDCDCVoltageGradually(corrected_dcdc)) {
            Serial.println("✅ DC/DC ridotto per sbloccare gap eccessivo");
        } else {
            Serial.println("❌ Errore riduzione DC/DC");
        }
        return; // Attendi stabilizzazione dopo correzione
        
    } else if (supercap_to_dcdc_gap > high_gap) {
        Serial.println("⚠️ GAP ALTO: " + String(supercap_to_dcdc_gap * 1000, 0) + "mV > " + String(high_gap * 1000, 0) + "mV");
        Serial.println("🚀 INCREMENTO RIDOTTO: Gap alto, incremento più graduale");
        
        // *** INCREMENTO RIDOTTO PER GAP ALTO ***
        // Non uscire, ma usa incremento più piccolo
        
    } else if (supercap_to_dcdc_gap <= optimal_gap) {
        Serial.println("✅ GAP OTTIMALE: " + String(supercap_to_dcdc_gap * 1000, 0) + "mV <= " + String(optimal_gap * 1000, 0) + "mV");
        Serial.println("🚀 INCREMENTO STANDARD: Carica efficace, procedi normalmente");
        
    } else {
        Serial.println("📊 GAP ACCETTABILE: " + String(supercap_to_dcdc_gap * 1000, 0) + "mV");
        Serial.println("🚀 INCREMENTO NORMALE: Procedi con carica standard");
    }
    
    // *** CONTROLLO PRIORITARIO: FASE INTERMEDIA (1.6V-8V) ***
    const float DCDC_FIXED_PHASE_END = 8.0f;  // Fine fase DC/DC fisso
    
    if (continuous_voltage < DCDC_FIXED_PHASE_END) {
        // *** FASE INTERMEDIA: MANTIENI DC/DC FISSO A 8V ***
        float fixed_voltage = DCDC_FIXED_PHASE_END;
        
        Serial.println("🔧 === FASE INTERMEDIA RILEVATA ===");
        Serial.println("   Supercap: " + String(continuous_voltage, 3) + "V < " + String(DCDC_FIXED_PHASE_END, 1) + "V");
        Serial.println("   DC/DC attuale: " + String(_status.converter_voltage, 3) + "V");
        Serial.println("   DC/DC target: " + String(fixed_voltage, 1) + "V (FISSO)");
        Serial.println("   📛 STRATEGIA: Attendere che supercap raggiunga 8V prima di progressione");
        
        // Verifica se DC/DC è già a 8V
        if (abs(_status.converter_voltage - fixed_voltage) < 0.05f) {
            Serial.println("✅ DC/DC GIÀ A 8V: Attesa che supercap raggiunga 8V");
            Serial.println("   Gap attuale: " + String((fixed_voltage - continuous_voltage) * 1000, 0) + "mV");
            Serial.println("   ⏱️ STATO: Carica in corso con tensione fissa");
            
            // Reset timer per mantenere controllo continuo
            charge_session_start = current_time;
            return; // Non incrementare, mantieni fisso
        } else {
            Serial.println("🔧 REGOLAZIONE: Imposto DC/DC a 8V fisso");
            
            // Aggiorna corrente progressiva per 8V fisso
            float progressive_current = calculateProgressiveCurrent(continuous_voltage, fixed_voltage);
            debugLog("🔋 CORRENTE FASE INTERMEDIA:");
            debugLog("   Gap: " + String(fixed_voltage - continuous_voltage, 1) + "V");
            debugLog("   Corrente: " + String(progressive_current, 1) + "A");
            
            if (_mcp_manager && !_mcp_manager->setOverCurrentProtection(progressive_current)) {
                debugLog("❌ ERRORE: Aggiornamento corrente fase intermedia fallito");
            }
            
            // Imposta tensione fissa a 8V
            if (updateDCDCVoltageGradually(fixed_voltage)) {
                Serial.println("✅ DC/DC impostato a 8V fisso per fase intermedia");
            } else {
                Serial.println("❌ ERRORE: Impossibile impostare DC/DC a 8V fisso");
            }
            
            // Reset timer per prossimo controllo
            charge_session_start = current_time;
            return;
        }
    }
    
    // *** CONTINUA CON FASE PROGRESSIVA (≥8V) ***
    Serial.println("🚀 === FASE PROGRESSIVA ATTIVA ===");
    Serial.println("   Supercap: " + String(continuous_voltage, 3) + "V >= " + String(DCDC_FIXED_PHASE_END, 1) + "V");
    Serial.println("   Procedo con carica progressiva normale");
    
    // *** AGGIUSTAMENTO INCREMENTALE A DUE FASI (SOLO SE GAP OK) ***
    float increment_percentage;
    
    // *** STRATEGIA A DUE FASI: VELOCE FINO A VMIN, POI PRECISA ***
    float distance_from_vmax = target_voltage - continuous_voltage;
    float distance_from_vmin = continuous_voltage - _config.activation_voltage;
    
    debugLog("🚢 AGGIUSTAMENTO A DUE FASI (GAP VERIFICATO):");
    debugLog("   Distanza da Vmin: " + String(distance_from_vmin, 3) + "V");
    debugLog("   Distanza da Vmax: " + String(distance_from_vmax, 3) + "V");
    debugLog("   Vmin (attivazione): " + String(_config.activation_voltage, 3) + "V");
    debugLog("   Vmax (target): " + String(target_voltage, 3) + "V");
    debugLog("   Trucco nautico: Ferma a Vmax-450mV = " + String(target_voltage - 0.45f, 3) + "V");
    

    
    // *** STRATEGIA INCREMENTO INTELLIGENTE BASATA SU GAP ***
    float voltage_increment;
    
    if (supercap_to_dcdc_gap > high_gap) {
        // Gap alto: incremento ridotto per evitare di aumentare ulteriormente il gap
        voltage_increment = 0.1f; // 100mV per gap > 1.2V
        Serial.println("📈 INCREMENTO RIDOTTO: " + String(voltage_increment * 1000, 0) + "mV (gap alto)");
    } else if (supercap_to_dcdc_gap <= optimal_gap) {
        // Gap ottimale: incremento normale
        voltage_increment = 0.2f; // 200mV per gap ottimale
        Serial.println("📈 INCREMENTO STANDARD: " + String(voltage_increment * 1000, 0) + "mV (gap ottimale)");
    } else {
        // Gap intermedio: incremento normale ma controllato
        voltage_increment = 0.15f; // 150mV per gap intermedio
        Serial.println("📈 INCREMENTO CONTROLLATO: " + String(voltage_increment * 1000, 0) + "mV (gap intermedio)");
    }
    
    // *** FIX: USA SEMPRE IL VALORE PIÙ ALTO TRA converter_voltage E continuous_voltage ***
    float base_voltage = max(_status.converter_voltage, continuous_voltage + 0.1f);
    float new_dcdc_voltage = base_voltage + voltage_increment;
    
    Serial.println("⚡ INCREMENTO CORRETTO:");
    Serial.println("   Base: " + String(base_voltage, 3) + "V (max tra DC/DC e supercap+0.1V)");
    Serial.println("   Incremento: +" + String(voltage_increment, 1) + "V");
    Serial.println("   Nuovo target: " + String(new_dcdc_voltage, 3) + "V");
    
    // *** LOG CRITICO: VERIFICO I VALORI INTERMEDI ***
    Serial.println("🚨 DEBUG CALCOLO DETTAGLIATO:");
    Serial.println("   _status.converter_voltage: " + String(_status.converter_voltage, 3) + "V");
    Serial.println("   continuous_voltage: " + String(continuous_voltage, 3) + "V");
    Serial.println("   continuous_voltage + 0.1V: " + String(continuous_voltage + 0.1f, 3) + "V");
    Serial.println("   max() risultato: " + String(base_voltage, 3) + "V");
    Serial.println("   voltage_increment: " + String(voltage_increment, 3) + "V");
    Serial.println("   base_voltage + increment: " + String(new_dcdc_voltage, 3) + "V");
    Serial.println("   QUESTO DEVE ESSERE 11.762V!");
    
    Serial.println("📈 INCREMENTO LINEARE UNIFORME:");
    Serial.println("   Step fisso: +" + String(voltage_increment, 1) + "V");
    Serial.println("   Strategia: SEMPRE LINEARE (comportamento identico)");
    
    // *** LIMITE SICURO BASATO SU TARGET NAUTICO + MARGINE GAP ***
    // CORREZIONE CRITICA: Il DC/DC deve poter superare Vmax per raggiungere il target nautico
    // Nuovo limite = Target nautico + margine gap sicuro (permette di raggiungere 14.350V)
    
    float nautical_target = target_voltage - 0.30f; // Target nautico (Vmax - 300mV)
    float safe_gap_margin = 0.6f; // Margine per gap DC/DC-supercap (600mV sicuro per 3500F)
    float max_voltage = nautical_target + safe_gap_margin; // Limite intelligente: consente raggiungimento target
    
    float min_margin = target_voltage * 0.001f; // 0.1% del target
    float min_voltage = continuous_voltage + min_margin;
    
    // *** LOG CRITICO LIMITI NAUTICO CORRETTI ***
    Serial.println("🚨 DEBUG LIMITI TRUCCO NAUTICO CORRETTI:");
    Serial.println("   new_dcdc_voltage PRIMA limiti: " + String(new_dcdc_voltage, 3) + "V");
    Serial.println("   target_voltage EEPROM (Vmax): " + String(target_voltage, 3) + "V");
    Serial.println("   nautical_target (Vmax-300mV): " + String(nautical_target, 3) + "V");
    Serial.println("   safe_gap_margin: " + String(safe_gap_margin * 1000, 0) + "mV");
    Serial.println("   max_voltage (nautico+gap): " + String(max_voltage, 3) + "V");
    Serial.println("   min_voltage (supercap+0.1%): " + String(min_voltage, 3) + "V");
    
    // Applica limiti corretti con sicurezza assoluta
    float original_new_dcdc = new_dcdc_voltage;
    new_dcdc_voltage = min(new_dcdc_voltage, max_voltage);
    if (new_dcdc_voltage != original_new_dcdc) {
        Serial.println("🚨 LIMITE NAUTICO+GAP APPLICATO: " + String(original_new_dcdc, 3) + "V → " + String(new_dcdc_voltage, 3) + "V");
    } else {
        Serial.println("✅ LIMITE NAUTICO+GAP OK: " + String(new_dcdc_voltage, 3) + "V <= " + String(max_voltage, 3) + "V");
    }
    
    // *** SICUREZZA ASSOLUTA: MAI OLTRE VMAX REALE DEI SUPERCAP ***
    float absolute_safety_limit = target_voltage + 0.1f; // Vmax + 100mV tolleranza tecnica
    if (new_dcdc_voltage > absolute_safety_limit) {
        Serial.println("🛡️ SICUREZZA ASSOLUTA: " + String(new_dcdc_voltage, 3) + "V → " + String(absolute_safety_limit, 3) + "V (Vmax+100mV)");
        new_dcdc_voltage = absolute_safety_limit;
    }
    
    original_new_dcdc = new_dcdc_voltage;
    new_dcdc_voltage = max(new_dcdc_voltage, min_voltage);
    if (new_dcdc_voltage != original_new_dcdc) {
        Serial.println("🚨 LIMITE BASSO APPLICATO: " + String(original_new_dcdc, 3) + "V → " + String(new_dcdc_voltage, 3) + "V");
    } else {
        Serial.println("✅ LIMITE BASSO OK: " + String(new_dcdc_voltage, 3) + "V >= " + String(min_voltage, 3) + "V");
    }
    
    Serial.println("   new_dcdc_voltage DOPO limiti: " + String(new_dcdc_voltage, 3) + "V");
    Serial.println("   🎯 CORREZIONE APPLICATA: Ora può raggiungere target nautico " + String(nautical_target, 3) + "V!");
    
    debugLog("🔧 AGGIUSTAMENTO CONTINUO CON FEEDBACK:");
    debugLog("   Da: " + String(_status.converter_voltage, 3) + "V");
    debugLog("   A: " + String(new_dcdc_voltage, 3) + "V");
    debugLog("   Incremento: +" + String(voltage_increment * 1000, 0) + "mV");
    debugLog("   Controllo gap: Prossima verifica tra 10s se gap > 300mV");
    
    // *** AGGIUSTAMENTO CORRENTE PROGRESSIVA AD OGNI INCREMENTO ***
    float progressive_current = calculateProgressiveCurrent(continuous_voltage, new_dcdc_voltage);
    debugLog("🔋 AGGIORNAMENTO CORRENTE PROGRESSIVA:");
    debugLog("   Gap attuale: " + String(new_dcdc_voltage - continuous_voltage, 1) + "V");
    debugLog("   Nuova corrente: " + String(progressive_current, 1) + "A");
    
    // Aggiorna la corrente progressiva
    if (_mcp_manager && !_mcp_manager->setOverCurrentProtection(progressive_current)) {
        debugLog("❌ ERRORE: Aggiornamento corrente progressiva fallito");
    }
    
    // *** AGGIUSTAMENTO TENSIONE DC/DC IN TEMPO REALE (SENZA RIAVVIO) ***
    Serial.println("🔧 CHIAMATA updateDCDCVoltageGradually(" + String(new_dcdc_voltage, 3) + "V)...");
    Serial.println("🔍 DEBUG PRE-CHIAMATA: _status.converter_voltage = " + String(_status.converter_voltage, 3) + "V");
    
    // *** LOG CRITICO: VERIFICO CHE IL VALORE CORRETTO ARRIVI ALLA FUNZIONE ***
    Serial.println("🚨 DEBUG CRITICO PASSAGGIO PARAMETRO:");
    Serial.println("   Valore calcolato new_dcdc_voltage: " + String(new_dcdc_voltage, 3) + "V");
    Serial.println("   Questo dovrebbe essere 11.762V, NON 11.526V!");
    Serial.println("   Se vedi 11.526V qui, il bug è PRIMA di questa chiamata!");
    
    bool update_result = updateDCDCVoltageGradually(new_dcdc_voltage);
    Serial.println("🔍 DEBUG POST-CHIAMATA: _status.converter_voltage = " + String(_status.converter_voltage, 3) + "V");
    Serial.println("🔧 RISULTATO updateDCDCVoltageGradually: " + String(update_result ? "SUCCESS" : "FAILED"));
    
    // *** VERIFICA CRITICA MCP RESPONSE ***
    if (update_result) {
        float expected_voltage = new_dcdc_voltage;
        float actual_voltage = _status.converter_voltage;
        float mcp_error = abs(expected_voltage - actual_voltage);
        
        Serial.println("🔍 VERIFICA MCP RESPONSE:");
        Serial.println("   Richiesto: " + String(expected_voltage, 3) + "V");
        Serial.println("   Ottenuto: " + String(actual_voltage, 3) + "V");
        Serial.println("   Errore: " + String(mcp_error * 1000, 0) + "mV");
        
        if (mcp_error > 0.1f) {
            Serial.println("   ⚠️ MCP NON RISPONDE CORRETTAMENTE!");
            Serial.println("   POSSIBILE CAUSA: Problema comunicazione SPI o MCP bloccato");
        } else {
            Serial.println("   ✅ MCP risponde correttamente - problema FISICO downstream");
        }
    }
    
    if (update_result) {
        Serial.println("✅ DC/DC aggiustato in tempo reale (carica continua con feedback + corrente progressiva)");
        Serial.println("✅ Nuova tensione DC/DC: " + String(_status.converter_voltage, 3) + "V");
        charge_session_start = current_time; // Reset timer per nuovo controllo
    } else {
        Serial.println("❌ ERRORE aggiustamento DC/DC continuo - TRANSIZIONE A ERROR STATE");
        changeState(CHARGER_ERROR);
    }
}

void SupercapCharger::handleChargingSolarState() {
    // SOLARE = MANTENIMENTO LIMITATO (12V fissi, 2A max)
    
    // Verifica se solare è ancora disponibile
    if (!isSolarAvailable()) {
        debugLog("Pannello solare non più disponibile, passaggio a DC/DC");
        // *** CONTROLLO FLAG ISTERESI PRIMA DEL FALLBACK ***
        if (_status.vmax_reached_flag && !_status.charging_allowed) {
            debugLog("🚨 FALLBACK SOLARE BLOCCATO: Flag isteresi attivi, passaggio a MAINTAINING");
            changeState(CHARGER_MAINTAINING);
        } else {
            changeState(CHARGER_CHARGING_DC_PROGRESSIVE);
        }
        return;
    }
    
    // Se supercap scende sotto 11V, solare non è più efficace (esce 12V fissi)
    if (_status.supercap_voltage < 11.0f) {
        debugLog("Supercap " + String(_status.supercap_voltage, 1) + "V < 11V, solare inefficace (12V fissi), passaggio a DC/DC");
        // *** CONTROLLO FLAG ISTERESI PRIMA DEL FALLBACK ***
        if (_status.vmax_reached_flag && !_status.charging_allowed) {
            debugLog("🚨 FALLBACK SOLARE BLOCCATO: Flag isteresi attivi, passaggio a MAINTAINING");
            changeState(CHARGER_MAINTAINING);
        } else {
            changeState(CHARGER_CHARGING_DC_PROGRESSIVE);
        }
        return;
    }
    
    // Verifica se mantenimento è completato
    float current_supercap_voltage = getSupercapVoltageForDecision(CRITICAL_DECISION);
    if (current_supercap_voltage >= _config.target_voltage - _config.voltage_tolerance) {
        debugLog("Mantenimento solare completato");
        changeState(CHARGER_MAINTAINING);
        return;
    }
    
    // Abilita carica solare se non attiva
    if (!_status.solar_enabled) {
        if (!enableSolarCharging()) {
            debugLog("ERRORE: Impossibile abilitare solare");
            // *** CONTROLLO FLAG ISTERESI PRIMA DEL FALLBACK ***
            if (_status.vmax_reached_flag && !_status.charging_allowed) {
                debugLog("🚨 FALLBACK SOLARE BLOCCATO: Flag isteresi attivi, passaggio a MAINTAINING");
                changeState(CHARGER_MAINTAINING);
            } else {
                changeState(CHARGER_CHARGING_DC_PROGRESSIVE);
            }
            return;
        }
    }
    
    debugLog("Mantenimento solare attivo (12V fissi): " + String(_status.supercap_voltage, 2) + "V - " + String(_status.charge_current, 1) + "A");
}


void SupercapCharger::handleErrorState() {
    // Rimane in errore fino a reset manuale
    static unsigned long last_error_log = 0;
    if (millis() - last_error_log > 10000) { // Log ogni 10 secondi
        debugLog("❌ SISTEMA IN ERRORE: " + getErrorDescription());
        debugLog("   Per ripristinare: chiamare resetErrors() o riavviare il sistema");
        last_error_log = millis();
    }
    
    // Assicura che tutte le fonti siano spente in stato errore
    static unsigned long last_safety_check = 0;
    if (millis() - last_safety_check > 5000) { // Controllo sicurezza ogni 5 secondi
        disableAllSources();
        last_safety_check = millis();
    }
}

void SupercapCharger::handleMaintainingState() {
    // *** CONTROLLO SICUREZZA GLOBALE PRIORITARIO ***
    if (!isSystemSafeToOperate()) {
        Serial.println("🔑 SICUREZZA: handleMaintainingState() BLOCCATO - CHIAVE OFF");
        return;
    }
    
    VERBOSE_LOG("🔧 MANTENIMENTO: Tensione=" + String(_status.supercap_voltage, 2) + "V, Target=" + String(_config.target_voltage, 2) + "V");
    
    // *** LOG IMMEDIATO PER DEBUG - SENZA CONDIZIONI ***
    Serial.println("🔍 HANDLEMANINTAINING CHIAMATA - TIMESTAMP: " + String(millis()));
    debugLog("🔍 HANDLEMANINTAINING CHIAMATA - TIMESTAMP: " + String(millis()));
    
    static unsigned long last_maintain_check = 0;
    static bool target_stabilized = false;
    static unsigned long target_stable_time = 0;
    
    if (millis() - last_maintain_check < 1000) {
        Serial.println("🔍 HANDLEMANINTAINING: SKIP per timing (< 1000ms)");
        return; // Controllo ogni 1 secondo (più frequente)
    }
    last_maintain_check = millis();
    
    Serial.println("🔍 HANDLEMANINTAINING: Inizia controllo completo");
    
    float target_voltage = _config.target_voltage; // Target dinamico
    
    debugLog("🔍 CONTROLLO MANTENIMENTO CONTINUO:");
    debugLog("   Target dinamico: " + String(target_voltage, 3) + "V");
    debugLog("   Tensione attuale: " + String(_status.supercap_voltage, 3) + "V");
    
    // *** LETTURA TENSIONE CONTINUA (SENZA STACCARE) ***
    // La tensione misurata È sempre quella del supercap!
    ADCManager::ADCValues continuous_adc = ADCManager::readAllChannels(true);
    float real_voltage = continuous_adc.voltage[3];
    _status.supercap_voltage = real_voltage;
    
    // *** SOGLIE ISTERESI CON TRUCCO NAUTICO ***
    float reactivation_threshold = _config.activation_voltage;  // Vmin da EEPROM (es: 13.0V)
    
    // *** LOG FORZATO PER DEBUG IMMEDIATO ***
    Serial.println("🚨 DEBUG HANDLEMANINTAINING - VALORI ISTERESI:");
    Serial.println("   VMin (reactivation_threshold): " + String(reactivation_threshold, 3) + "V");
    Serial.println("   VMax (target_voltage): " + String(target_voltage, 3) + "V");
    Serial.println("   Tensione reale attuale: " + String(real_voltage, 3) + "V");
    Serial.println("   Test riattivazione: " + String(real_voltage, 3) + "V <= " + String(reactivation_threshold, 3) + "V ? " + String(real_voltage <= reactivation_threshold ? "SÌ" : "NO"));
    Serial.println("   vmax_reached_flag: " + String(_status.vmax_reached_flag ? "TRUE" : "FALSE"));
    Serial.println("   charging_allowed: " + String(_status.charging_allowed ? "TRUE" : "FALSE"));
    
    debugLog("🚨 DEBUG HANDLEMANINTAINING - VALORI ISTERESI:");
    debugLog("   VMin (reactivation_threshold): " + String(reactivation_threshold, 3) + "V");
    debugLog("   VMax (target_voltage): " + String(target_voltage, 3) + "V");
    debugLog("   Tensione reale attuale: " + String(real_voltage, 3) + "V");
    debugLog("   Test riattivazione: " + String(real_voltage, 3) + "V <= " + String(reactivation_threshold, 3) + "V ? " + String(real_voltage <= reactivation_threshold ? "SÌ" : "NO"));
    debugLog("   vmax_reached_flag: " + String(_status.vmax_reached_flag ? "TRUE" : "FALSE"));
    debugLog("   charging_allowed: " + String(_status.charging_allowed ? "TRUE" : "FALSE"));
    
    // 🚢 TRUCCO NAUTICO: Completamento anticipato DINAMICO (Vmax - 800mV) - STACCO IMMEDIATO TEST
    // Ottimizzato per stacco immediato senza attese lunghe per pochi mV  
    float completion_offset = 0.4f; // 400mV unificato con selectOptimalSource
    float completion_threshold = target_voltage - completion_offset; // Dinamico da EEPROM
    
    float distance_to_target = target_voltage - real_voltage;
    float distance_to_fake_target = completion_threshold - real_voltage;
    float completion_current = (real_voltage / target_voltage) * 100.0f;
    
    debugLog("📊 ANALISI MANTENIMENTO NAUTICO:");
    debugLog("   Tensione reale: " + String(real_voltage, 3) + "V");
    debugLog("   Target reale: " + String(target_voltage, 3) + "V");
    debugLog("   Target anticipato: " + String(completion_threshold, 3) + "V (-" + String(completion_offset * 1000, 0) + "mV)");
    debugLog("   Completamento apparente: " + String(completion_current, 1) + "%");
    debugLog("   Distanza da target reale: " + String(distance_to_target * 1000, 0) + "mV");
    debugLog("   Distanza da target anticipato: " + String(distance_to_fake_target * 1000, 0) + "mV");
    
    debugLog("🎯 SOGLIE ISTERESI NAUTICHE:");
    debugLog("   Riattivazione (Vmin): " + String(reactivation_threshold, 3) + "V");
    debugLog("   Completamento anticipato: " + String(completion_threshold, 3) + "V");
    debugLog("   🚢 TRUCCO: -150mV dal target reale per stacco rapido nautico");
    
    // *** CONTROLLO SCARICA ATTIVA PER SUPERCAP SOVRACCARICHI ***
    if (real_voltage > target_voltage + 0.5f) { // Se supercap > target + 500mV
        static unsigned long overcharge_start = 0;
        static unsigned long last_overcharge_log = 0;
        
        if (overcharge_start == 0) {
            overcharge_start = millis();
            Serial.println("🔋 SUPERCAP SOVRACCARICHI: " + String(real_voltage, 3) + "V > " + String(target_voltage + 0.5f, 3) + "V");
        }
        
        unsigned long overcharge_duration = millis() - overcharge_start;
        
        // Log ogni 30 secondi
        if (millis() - last_overcharge_log > 30000) {
            Serial.println("⚡ SCARICA NATURALE: " + String(real_voltage, 3) + "V da " + String(overcharge_duration/1000) + "s");
            Serial.println("   Target: " + String(target_voltage, 3) + "V (-" + String((real_voltage - target_voltage) * 1000, 0) + "mV)");
            last_overcharge_log = millis();
        }
        
        // Se sovraccarico persiste per più di 10 minuti, permettere ricarica controllata
        // SOLO se tensione è scesa sotto il target nautico (VMax-400mV)
        if (overcharge_duration > 600000) { // 10 minuti
            if (real_voltage < completion_threshold) {
                Serial.println("🚨 SOVRACCARICO PERSISTENTE: Reset flag per bilanciamento (tensione sotto target nautico)");
                _status.vmax_reached_flag = false;
                _status.charging_allowed = true;
                overcharge_start = 0;
            } else {
                Serial.println("🚨 SOVRACCARICO PERSISTENTE: Mantenimento blocco (tensione ancora sopra target nautico)");
                Serial.println("   Tensione: " + String(real_voltage, 3) + "V > Target nautico: " + String(completion_threshold, 3) + "V");
            }
        }
    } else {
        // Reset timer se tensione rientra
        static unsigned long overcharge_start = 0;
        overcharge_start = 0;
    }
    
    // *** CONTROLLO COMPLETAMENTO ANTICIPATO CON FLAG ISTERESI ***
    if (real_voltage >= completion_threshold) {
        if (!target_stabilized) {
            target_stabilized = true;
            target_stable_time = millis();
            
            // *** IMPOSTA FLAG VMAX RAGGIUNTO ***
            _status.vmax_reached_flag = true;
            _status.charging_allowed = false;
            
            debugLog("🎉 TARGET ANTICIPATO RAGGIUNTO: " + String(real_voltage, 3) + "V >= " + String(completion_threshold, 3) + "V");
            debugLog("🚢 STRATEGIA NAUTICA: Simulazione completamento a Vmax-150mV (stacco rapido)");
            debugLog("🚨 FLAG ISTERESI: vmax_reached_flag = TRUE, charging_allowed = FALSE");
            debugLog("💡 BLOCCO CARICA: Nessuna ricarica possibile fino a VMin (" + String(reactivation_threshold, 3) + "V)");
            debugLog("🔌 DISCONNESSIONE IMMEDIATA DC/DC per efficienza");
            
            // *** DISCONNESSIONE IMMEDIATA AL TRUCCO ANTICIPATO ***
            disableAllSources();
            debugLog("✅ TUTTE LE FONTI DISCONNESSE - Trucco nautico attivo");
            
        } else {
            // Resto in mantenimento passivo finché non scendo a Vmin
            unsigned long passive_duration = millis() - target_stable_time;
            
            // Log ogni 30 secondi
            static unsigned long last_passive_log = 0;
            if (millis() - last_passive_log > 30000) {
                debugLog("💤 MANTENIMENTO PASSIVO NAUTICO: " + String(real_voltage, 3) + "V/" + String(completion_threshold, 1) + "V (trucco)");
                debugLog("   Durata passiva: " + String(passive_duration/1000) + "s");
                debugLog("   🚨 FLAG PROTEZIONE: vmax_reached=" + String(_status.vmax_reached_flag ? "TRUE" : "FALSE") + ", charging_allowed=" + String(_status.charging_allowed ? "TRUE" : "FALSE"));
                debugLog("   🚢 Target reale non raggiunto: " + String(target_voltage, 1) + "V (intenzionale)");
                debugLog("   💡 Beneficio: DC/DC spento, nessun overshoot, efficienza massima");
                last_passive_log = millis();
            }
        }
    } else {
        // Non ho ancora raggiunto nemmeno il target anticipato
        target_stabilized = false;
        debugLog("🔄 Tensione sotto target anticipato, continuo mantenimento con flag: vmax_reached=" + String(_status.vmax_reached_flag ? "TRUE" : "FALSE"));
        
        // *** CONTROLLO FEEDBACK ANCHE IN MANTENIMENTO (OGNI 30 SECONDI) ***
        static unsigned long last_feedback_check = 0;
        if (millis() - last_feedback_check > 30000) { // Controllo ogni 30 secondi
            last_feedback_check = millis();
            
            // Se DC/DC è attivo, verifica gap
            if (_status.dcdc_enabled) {
                float dcdc_voltage = _status.converter_voltage;
                float supercap_voltage = real_voltage;
                float gap = dcdc_voltage - supercap_voltage;
                
                debugLog("🔍 CONTROLLO FEEDBACK MANTENIMENTO:");
                debugLog("   DC/DC: " + String(dcdc_voltage, 3) + "V");
                debugLog("   Supercap: " + String(supercap_voltage, 3) + "V");
                debugLog("   Gap: " + String(gap * 1000, 0) + "mV");
                
                // Se gap > 500mV in mantenimento, è anomalo
                if (gap > 0.5f) {
                    debugLog("⚠️ GAP ANOMALO IN MANTENIMENTO: " + String(gap * 1000, 0) + "mV > 500mV");
                    debugLog("🔧 RIDUZIONE DC/DC: Aggiustamento per correggere gap");
                    
                    // Riduci DC/DC per avvicinarlo al supercap
                    float corrected_dcdc = supercap_voltage + 0.2f; // 200mV sopra supercap
                    corrected_dcdc = max(corrected_dcdc, _config.dcdc_min_voltage);
                    corrected_dcdc = min(corrected_dcdc, target_voltage);
                    
                    if (updateDCDCVoltageGradually(corrected_dcdc)) {
                        debugLog("✅ DC/DC corretto a " + String(corrected_dcdc, 3) + "V per eliminare gap");
                    }
                } else {
                    debugLog("✅ Gap normale in mantenimento: " + String(gap * 1000, 0) + "mV <= 500mV");
                }
            }
        }
    }
    
    // *** CONTROLLO RIATTIVAZIONE CON RESET FLAG (SOLO SE VMIN RAGGIUNTO) ***
    // *** CORREZIONE BUG CRITICO: TOLLERANZA FLOATING POINT ***
    float reactivation_tolerance = 0.050f; // 50mV tolleranza per compensare imprecisioni floating point
    float effective_vmin = reactivation_threshold - reactivation_tolerance; // VMin effettivo = 13.5V - 50mV = 13.45V
    
    Serial.println("🚨 CONTROLLO CRITICO RIATTIVAZIONE:");
    Serial.println("   real_voltage: " + String(real_voltage, 3) + "V");
    Serial.println("   reactivation_threshold: " + String(reactivation_threshold, 3) + "V");
    Serial.println("   reactivation_tolerance: " + String(reactivation_tolerance * 1000, 0) + "mV");
    Serial.println("   effective_vmin: " + String(effective_vmin, 3) + "V");
    Serial.println("   Test CORRETTO: " + String(real_voltage, 3) + " <= " + String(effective_vmin, 3) + " ? " + String(real_voltage <= effective_vmin ? "SÌ - DOVREBBE RIATTIVARE" : "NO - RESTA IN MANTENIMENTO"));
    
    if (real_voltage <= effective_vmin) {
        Serial.println("✅ CONDIZIONE RIATTIVAZIONE SODDISFATTA!");
        
        if (target_stabilized) {
            debugLog("🔄 RIATTIVAZIONE: Tensione scesa a Vmin " + String(real_voltage, 3) + "V <= " + String(reactivation_threshold, 3) + "V");
            debugLog("🚢 CICLO NAUTICO: Inizio nuovo ciclo di carica fino al target anticipato");
        } else {
            debugLog("🔄 RIATTIVAZIONE: Tensione " + String(real_voltage, 3) + "V <= Vmin " + String(reactivation_threshold, 3) + "V");
        }
        
        // *** RESET FLAG ISTERESI - ORA PUÒ CARICARE DI NUOVO ***
        _status.vmax_reached_flag = false;
        _status.charging_allowed = true;
        
        Serial.println("✅ RESET FLAG ISTERESI: vmax_reached_flag = FALSE, charging_allowed = TRUE");
        debugLog("✅ RESET FLAG ISTERESI: vmax_reached_flag = FALSE, charging_allowed = TRUE");
        debugLog("🔓 SBLOCCO CARICA: Ora può ricaricare dopo aver raggiunto VMin");
        debugLog("💡 RESET DC/DC: Fatto al momento giusto in selectOptimalSource() quando supera Vmax-delta");
        debugLog("🎯 GARANZIA: La prossima carica partirà SEMPRE da 8V grazie al reset DC/DC");
        
        // Reset stato di stabilizzazione
        target_stabilized = false;
        
        // *** CONTROLLO CRITICO: SOGLIA PRE-CARICA VS RIATTIVAZIONE ***
        Serial.println("🔍🔍🔍 === CONTROLLO CRITICO TRANSIZIONE STATO ===");
        Serial.println("   Tensione SC attuale: " + String(real_voltage, 3) + "V");
        Serial.println("   Soglia pre-carica: " + String(_config.precharge_voltage, 3) + "V");
        Serial.println("   Soglia riattivazione (Vmin): " + String(reactivation_threshold, 3) + "V");
        Serial.println("   Test per pre-carica: " + String(real_voltage, 3) + " < " + String(_config.precharge_voltage, 3) + " ? " + (real_voltage < _config.precharge_voltage ? "SÌ" : "NO"));
        Serial.println("   Batteria disponibile: " + String(_status.battery_voltage, 2) + "V >= " + String(_config.min_battery_voltage, 2) + "V ? " + (_status.battery_voltage >= _config.min_battery_voltage ? "SÌ" : "NO"));
        
        // *** DECISIONE BASATA SU SOGLIA PRE-CARICA ***
        Serial.println("🔧 === DEBUG CRITICO TENSIONE ===");
        Serial.println("   real_voltage (lettura fresca): " + String(real_voltage, 3) + "V");
        Serial.println("   _status.supercap_voltage (cache): " + String(_status.supercap_voltage, 3) + "V");
        Serial.println("   _config.precharge_voltage: " + String(_config.precharge_voltage, 3) + "V");
        Serial.println("   Test decisione: " + String(real_voltage, 3) + " < " + String(_config.precharge_voltage, 3) + " ? " + (real_voltage < _config.precharge_voltage ? "SÌ" : "NO"));
        Serial.println("================================");
        
        // *** FORZA SYNC: USA VALORE APPENA LETTO ***
        _status.supercap_voltage = real_voltage; // CRITICO: Sincronizza con lettura fresca
        
        if (real_voltage < _config.precharge_voltage) {
            // Sotto soglia pre-carica - Deve andare in PRE_CHARGING_MIN
            Serial.println("🟡 DECISIONE: PRE-CARICA (SC < " + String(_config.precharge_voltage, 3) + "V)");
        if (_status.battery_voltage >= _config.min_battery_voltage) {
                Serial.println("🔋 Riattivazione con batteria → PRE_CHARGING_MIN");
                debugLog("🔋 Riattivazione con batteria → PRE_CHARGING_MIN");
            changeState(CHARGER_PRE_CHARGING_MIN);
            } else {
                Serial.println("🚫 Batteria insufficiente per pre-carica: " + String(_status.battery_voltage, 2) + "V < " + String(_config.min_battery_voltage, 2) + "V");
                debugLog("🚫 Batteria insufficiente per pre-carica");
                changeState(CHARGER_STANDBY);
            }
        } else {
            // Sopra soglia pre-carica - Può andare direttamente a DC progressivo
            Serial.println("🟢 DECISIONE: DC PROGRESSIVO (SC >= " + String(_config.precharge_voltage, 3) + "V)");
            if (_status.battery_voltage >= _config.min_battery_voltage) {
                Serial.println("🔋 Riattivazione con batteria → DC_PROGRESSIVE");
                debugLog("🔋 Riattivazione con batteria → DC_PROGRESSIVE");
                changeState(CHARGER_CHARGING_DC_PROGRESSIVE);
        } else if (isSolarAvailable()) {
                Serial.println("☀️ Riattivazione con solare → SOLAR");
                debugLog("☀️ Riattivazione con solare → SOLAR");
            changeState(CHARGER_CHARGING_SOLAR);
        } else {
            Serial.println("⚠️ Nessuna fonte disponibile per riattivazione");
            debugLog("⚠️ Nessuna fonte disponibile per riattivazione");
            changeState(CHARGER_STANDBY);
        }
        }
        Serial.println("================================================");
        return;
    } else {
        Serial.println("💤 MANTENIMENTO: " + String(real_voltage, 3) + "V > " + String(effective_vmin, 3) + "V - Aspetto VMin-tolleranza");
        Serial.println("   💡 VMin originale: " + String(reactivation_threshold, 3) + "V - tolleranza " + String(reactivation_tolerance * 1000, 0) + "mV = " + String(effective_vmin, 3) + "V");
    }
    
    // *** CORREZIONE: RISPETTA SOLO VMIN - NESSUN MANTENIMENTO ATTIVO ***
    // Il trucco nautico funziona solo se rispettiamo l'isteresi VMin/VMax corretta!
    if (!target_stabilized && real_voltage < completion_threshold) {
        float voltage_deficit = completion_threshold - real_voltage;
        
        debugLog("⏳ MANTENIMENTO PASSIVO: Mancano " + String(voltage_deficit * 1000, 0) + "mV al target anticipato");
        debugLog("🛡️ CORREZIONE VMin/VMax: NESSUNA riattivazione fino a VMin (" + String(reactivation_threshold, 3) + "V)");
        debugLog("🚢 TRUCCO NAUTICO: Il target anticipato è solo per evitare overshoot, NON per riattivazione");
        debugLog("💡 LOGICA CORRETTA: Aspetto che scenda naturalmente a VMin prima di ricaricare");
        
        // *** NESSUNA RIATTIVAZIONE QUI - SOLO ATTESA PASSIVA ***
        // La carica si riattiva SOLO quando raggiungo VMin, non prima!
    }
}

void SupercapCharger::handleProtectionActiveState() {
    // Tenta recovery automatico dopo timeout
    if (millis() - _status.protection_start_time > _config.protection_timeout) {
        if (attemptProtectionRecovery()) {
            debugLog("Recovery automatico riuscito");
            changeState(CHARGER_STANDBY);
        } else {
            debugLog("Recovery automatico fallito, passaggio a errore");
            changeState(CHARGER_ERROR);
        }
    }
}

// === CONTROLLO FONTI ALIMENTAZIONE ===

bool SupercapCharger::enableBatteryCharging() {
    // *** CONTROLLO SICUREZZA GLOBALE PRIORITARIO ***
    if (!isSystemSafeToOperate()) {
        Serial.println("🔑 SICUREZZA: enableBatteryCharging() BLOCCATO - CHIAVE OFF");
        return false;
    }
    
    debugLog("Abilitazione carica da batteria...");
    
    // Disabilita altre fonti
    disableDCDCCharging();
    disableSolarCharging();
    
    // Attiva carica batteria tramite GPIO
    digitalWrite(PIN_ON_BATT, HIGH);
    delay(100); // Stabilizzazione
    
    _status.battery_enabled = true;
    _status.dcdc_enabled = false;
    _status.solar_enabled = false;
    _status.active_source = SOURCE_BATTERY;
    
    // *** DEBUG FORZATO ***
    Serial.println("   - active_source impostato a: " + String(_status.active_source));
    Serial.println("   - battery_enabled impostato a: " + String(_status.battery_enabled ? "SI" : "NO"));
    
    debugLog("Carica batteria abilitata - Corrente limitata a " + String(_config.precharge_current, 1) + "A");
    return true;
}

bool SupercapCharger::disableBatteryCharging() {
    digitalWrite(PIN_ON_BATT, LOW);
    _status.battery_enabled = false;
    if (_status.active_source == SOURCE_BATTERY) {
        _status.active_source = SOURCE_NONE;
    }
    debugLog("Carica batteria disabilitata");
    return true;
}

bool SupercapCharger::enableDCDCCharging(float voltage) {
    // *** CONTROLLO SICUREZZA GLOBALE PRIORITARIO ***
    if (!isSystemSafeToOperate()) {
        Serial.println("🔑 SICUREZZA: enableDCDCCharging() BLOCCATO - CHIAVE OFF");
        return false;
    }
    
    debugLog("Abilitazione convertitore DC/DC a " + String(voltage, 2) + "V...");
    
    // Verifica limiti tensione
    if (voltage < _config.dcdc_min_voltage || voltage > _config.dcdc_max_voltage) {
        debugLog("ERRORE: Tensione " + String(voltage, 1) + "V fuori dai limiti [" + String(_config.dcdc_min_voltage, 1) + "-" + String(_config.dcdc_max_voltage, 1) + "]V");
        return false;
    }
    
    // *** CONTROLLO PREVENTIVO DISCONNESSIONE SUPERCAP ***
    ADCManager::ADCValues preventive_check = ADCManager::readAllChannels(true);
    float supercap_check = preventive_check.voltage[3];
    
    // Se supercap legge tensione molto bassa (<0.5V) potrebbe essere scollegato
    if (supercap_check < 0.5f) {
        Serial.println("🚨 SUPERCAP DISCONNESSI: Tensione " + String(supercap_check, 3) + "V < 0.5V");
        Serial.println("⚠️ DIAGNOSI: Possibile disconnessione fisica supercap");
        Serial.println("🛑 BLOCCO DC/DC: Impedisco attivazione per evitare gap estremo");
        debugLog("ERRORE: Supercap apparentemente scollegati - blocco DC/DC preventivo");
        return false;
    }
    
    // Se gap iniziale sarebbe già troppo alto (>10V), blocca
    float initial_gap = voltage - supercap_check;
    if (initial_gap > 10.0f) {
        Serial.println("🚨 GAP INIZIALE ECCESSIVO: " + String(initial_gap, 1) + "V > 10V");
        Serial.println("🔌 DC/DC richiederebbe: " + String(voltage, 3) + "V");
        Serial.println("📊 Supercap attuale: " + String(supercap_check, 3) + "V");
        Serial.println("⚠️ RISCHIO: Gap così alto indica problema hardware");
        Serial.println("🛑 BLOCCO DC/DC: Prevenzione gap estremo");
        debugLog("ERRORE: Gap iniziale " + String(initial_gap, 1) + "V troppo alto - blocco preventivo");
        return false;
    }
    
    // Disabilita altre fonti
    disableBatteryCharging();
    disableSolarCharging();
    
    // *** FIX CRITICO: LETTURA DIRETTA SENZA STACCARE NULLA ***
    debugLog("🔍 LETTURA TENSIONE SUPERCAP CONTINUA (SENZA staccare batteria)...");
    
    // Lettura ADC diretta SENZA disconnettere batteria - la tensione è sempre quella del supercap!
    ADCManager::ADCValues real_adc = ADCManager::readAllChannels(true);
    float real_supercap_voltage = real_adc.voltage[3]; // PIN_ADC_SUPERCAP
    
    debugLog("📊 TENSIONE SUPERCAP: " + String(real_supercap_voltage, 3) + "V (lettura continua SENZA stacchi)");
    
    // *** AVVIO INTELLIGENTE PER RAMPA LINEARE GARANTITA ***
    float smart_voltage;
    
    if (real_supercap_voltage < _config.dcdc_start_voltage) {
        // Supercap sotto 8V: avvia da 8V (carica da zero)
        smart_voltage = _config.dcdc_start_voltage; // 8V
        debugLog("📈 CARICA DA ZERO: DC/DC avvia da " + String(smart_voltage, 1) + "V (supercap sotto 8V)");
    } else {
        // Supercap già carico: avvia da supercap + 0.2V per continuità lineare
        smart_voltage = real_supercap_voltage + 0.2f;
        debugLog("📈 CARICA CONTINUA: DC/DC avvia da " + String(smart_voltage, 3) + "V (supercap + 0.2V)");
    }
    
    debugLog("   Supercap attuale: " + String(real_supercap_voltage, 3) + "V");
    debugLog("   🎯 STRATEGIA: Avvio intelligente → rampa lineare 0.2V step → target");
    debugLog("   🔧 RAMPA ADATTIVA: Continua da dove era rimasto");
    
    // Aggiorna lo status con la tensione reale
    _status.supercap_voltage = real_supercap_voltage;
    
    // Imposta tensione tramite MCP4161 con valore intelligente
    if (!_mcp_manager->setOutputVoltageByFormula(smart_voltage)) {
        debugLog("ERRORE: Impossibile impostare tensione MCP4161");
        return false;
    }
    
    // *** AGGIORNA PROTEZIONE CORRENTE MCP4161 ***
    if (_mcp_manager) {
        bool current_protection_set = _mcp_manager->setOverCurrentProtection(_config.max_charge_current);
        if (current_protection_set) {
            debugLog("   🔧 MCP4161 protezione corrente aggiornata a " + String(_config.max_charge_current, 1) + "A");
        } else {
            debugLog("   ⚠️ MCP4161 protezione corrente NON aggiornata - mantiene valore precedente");
        }
    }
    
    delay(100); // Attesa stabilizzazione potenziometro
    
    // Abilita convertitore
    digitalWrite(PIN_ON_DC, HIGH);
    delay(200); // Attesa avvio convertitore
    
    _status.dcdc_enabled = true;
    _status.battery_enabled = false;
    _status.solar_enabled = false;
    _status.active_source = SOURCE_DC_CONV;
    
    // *** AGGIORNA CON PROTEZIONE PROGRESSIONE E GESTIONE RESET ***
    // Se _status.converter_voltage è 0 (reset automatico) o più basso, aggiorna sempre
    bool was_reset = (_status.converter_voltage <= 0.1f);
    
    if (was_reset || _status.converter_voltage < smart_voltage) {
        _status.converter_voltage = smart_voltage;
        if (was_reset) {
            debugLog("📈 AGGIORNAMENTO POST-RESET: converter_voltage 0V → " + String(smart_voltage, 3) + "V (ripartenza da reset)");
        } else {
            debugLog("📈 AGGIORNAMENTO PROGRESSIVO: converter_voltage → " + String(smart_voltage, 3) + "V (incremento normale)");
        }
    } else {
        debugLog("🛡️ PROTEZIONE PROGRESSIONE: Mantengo " + String(_status.converter_voltage, 3) + "V > " + String(smart_voltage, 3) + "V (progressione attiva)");
    }
     
     debugLog("✅ Convertitore DC/DC abilitato a " + String(smart_voltage, 3) + "V (avvio intelligente)");
     return true;
}

bool SupercapCharger::disableDCDCCharging() {
    digitalWrite(PIN_ON_DC, LOW);
    _status.dcdc_enabled = false;
    if (_status.active_source == SOURCE_DC_CONV) {
        _status.active_source = SOURCE_NONE;
    }
    debugLog("Convertitore DC/DC disabilitato");
    return true;
}

bool SupercapCharger::enableSolarCharging() {
    debugLog("Tentativo abilitazione pannello solare (DC/DC pull-up → 12V fissi, 2A max)");
    
    // *** CONTROLLO PRIORITARIO: SOLARE SOLO CON CHIAVE OFF ***
    if (isSystemSafeToOperate()) {
        debugLog("🚫 SOLARE BLOCCATO: CHIAVE ON rilevata - solare non permesso");
        debugLog("   Policy: Con chiave ON solo BATTERIA e DC/DC sono permessi");
        debugLog("   Motivo: Evitare interferenze tra solare (12V fissi) e controllo preciso DC/DC");
        return false;
    }
    
    // Verifica disponibilità solare
    if (!isSolarAvailable()) {
        debugLog("Pannello solare non disponibile");
        return false;
    }
    
    // LIMITAZIONE SOLARE: Solo se supercap > 11V (compatibile con 12V fissi)
    if (_status.supercap_voltage < 11.0f) {
        debugLog("LIMITAZIONE: Supercap " + String(_status.supercap_voltage, 1) + "V < 11V, solare non compatibile (esce 12V fissi)");
        return false;
    }
    
    // Disabilita altre fonti
    disableBatteryCharging();
    disableDCDCCharging();
    
    // Abilita carica solare
    digitalWrite(PIN_ON_SOLAR, LOW);  // LOW = ON per solare
    delay(100);
    
    _status.solar_enabled = true;
    _status.battery_enabled = false;
    _status.dcdc_enabled = false;
    _status.active_source = SOURCE_SOLAR;
    
    debugLog("☀️ SOLARE ABILITATO: Mantenimento a 12V fissi (max 2A) - SOLO CON CHIAVE OFF");
    return true;
}

bool SupercapCharger::disableSolarCharging() {
    digitalWrite(PIN_ON_SOLAR, HIGH);  // HIGH = SOLARE DISABILITATO ✅
    _status.solar_enabled = false;
    if (_status.active_source == SOURCE_SOLAR) {
        _status.active_source = SOURCE_NONE;
    }
    debugLog("Carica solare disabilitata");
    return true;
}

void SupercapCharger::disableAllSources() {
    digitalWrite(PIN_ON_BATT, LOW);   // LOW = BATTERIA DISABILITATA ✅
    digitalWrite(PIN_ON_DC, LOW);     // LOW = DC/DC DISABILITATO ✅ 
    digitalWrite(PIN_ON_SOLAR, HIGH); // HIGH = SOLARE DISABILITATO ✅
    
    _status.battery_enabled = false;
    _status.dcdc_enabled = false;
    _status.solar_enabled = false;
    _status.active_source = SOURCE_NONE;
    
    debugLog("Tutte le fonti di alimentazione disabilitate");
}

// === CONTROLLO TENSIONE PROGRESSIVO ===

float SupercapCharger::calculateOptimalDCDCVoltage() {
    float supercap_v = _status.supercap_voltage;
    float current_i = _status.current_filtered;
    float target_voltage = _config.target_voltage; // Target dinamico (12V, 14V, 15V, etc.)
    
    debugLog("🔧 CALCOLO TENSIONE CONVERTITORE FLESSIBILE:");
    debugLog("   Supercap attuale: " + String(supercap_v, 3) + "V");
    debugLog("   Target dinamico: " + String(target_voltage, 3) + "V");
    
    // *** CALCOLO PERCENTUALE COMPLETAMENTO ***
    float completion_percentage = (supercap_v / target_voltage) * 100.0f;
    debugLog("   Completamento: " + String(completion_percentage, 1) + "%");
    
    // *** PROTEZIONE PREVENTIVA BASATA SU PERCENTUALE ***
    if (completion_percentage >= 98.0f) {
        // Se al 98% del target o più, tensione convertitore minimale
        float minimal_voltage = target_voltage + (target_voltage * 0.003f); // +0.3% del target
        debugLog("🛑 ZONA CRITICA (≥98%): Tensione minimale +" + String((minimal_voltage - target_voltage) * 1000, 0) + "mV");
        return max(minimal_voltage, _config.dcdc_min_voltage);
    }
    
    // *** CALCOLO MARGINE PROPORZIONALE AL TARGET ***
    float distance_to_target = target_voltage - supercap_v;
    float distance_percentage = (distance_to_target / target_voltage) * 100.0f;
    
    debugLog("   Distanza: " + String(distance_to_target, 3) + "V (" + String(distance_percentage, 1) + "%)");
    
    float margin_percentage; // Margine come percentuale del target
    
    // *** MARGINI AUMENTATI DOPO DIODO BRUCIATO PER SICUREZZA ***
    if (distance_percentage <= 2.0f) {
        // Molto vicino (≤2% del target): margine ridotto ma sicuro
        margin_percentage = 1.0f; // 1.0% del target (aumentato da 0.2%)
        debugLog("   ZONA ULTRA-VICINA (≤2%): Margine " + String(margin_percentage, 1) + "% del target (SICUREZZA DIODO)");
        
    } else if (distance_percentage <= 5.0f) {
        // Vicino (≤5% del target): margine normale
        margin_percentage = 2.0f; // 2.0% del target (aumentato da 0.5%)
        debugLog("   ZONA VICINA (≤5%): Margine " + String(margin_percentage, 1) + "% del target (SICUREZZA DIODO)");
        
    } else if (distance_percentage <= 10.0f) {
        // Moderatamente lontano (≤10% del target): margine aumentato
        margin_percentage = 3.0f; // 3.0% del target (aumentato da 1.0%)
        debugLog("   ZONA MEDIA (≤10%): Margine " + String(margin_percentage, 1) + "% del target (SICUREZZA DIODO)");
        
    } else if (distance_percentage <= 20.0f) {
        // Lontano (≤20% del target): margine maggiore
        margin_percentage = 4.0f; // 4.0% del target (aumentato da 2.0%)
        debugLog("   ZONA LONTANA (≤20%): Margine " + String(margin_percentage, 1) + "% del target (SICUREZZA DIODO)");
        
    } else {
        // Molto lontano (>20% del target): margine massimo aumentato
        margin_percentage = 6.0f; // 6.0% del target (aumentato da 4.0%)
        debugLog("   ZONA MOLTO LONTANA (>20%): Margine " + String(margin_percentage, 1) + "% del target (SICUREZZA DIODO)");
    }
    
    // *** CALCOLO TENSIONE CONVERTITORE ***
    float margin_voltage = target_voltage * (margin_percentage / 100.0f);
    float target_dc_voltage = supercap_v + margin_voltage;
    
    // *** GAP MINIMO ASSOLUTO PER GARANTIRE CORRENTE DOPO DIODO BRUCIATO ***
    float min_gap = 0.5f; // Gap minimo 500mV per forzare corrente
    if ((target_dc_voltage - supercap_v) < min_gap) {
        target_dc_voltage = supercap_v + min_gap;
        debugLog("🔥 SICUREZZA DIODO: Gap aumentato a " + String(min_gap * 1000, 0) + "mV minimo");
    }
    
    debugLog("   Margine calcolato: " + String(margin_voltage * 1000, 0) + "mV");
    
    // *** LIMITI ASSOLUTI PROPORZIONALI ***
    float absolute_max = target_voltage - (target_voltage * 0.003f); // Target - 0.3%
    if (target_dc_voltage > absolute_max) {
        debugLog("🛡️ LIMITE ASSOLUTO: " + String(target_dc_voltage, 3) + "V → " + String(absolute_max, 3) + "V");
        target_dc_voltage = absolute_max;
    }
    
    // *** LIMITE MINIMO HARDWARE ***
    if (target_dc_voltage < _config.dcdc_min_voltage) {
        target_dc_voltage = _config.dcdc_min_voltage;
        debugLog("🔧 LIMITE MINIMO HW: Impostato a " + String(_config.dcdc_min_voltage, 1) + "V");
    }
    
    // *** AGGIUSTAMENTO PER CORRENTE ALTA (PROPORZIONALE) ***
    float current_threshold = _config.max_charge_current * 0.7f;
    if (current_i > current_threshold) {
        float reduction_percentage = 2.0f; // Riduci del 2% del target
        float reduction_voltage = target_voltage * (reduction_percentage / 100.0f);
        float min_allowed = supercap_v + (target_voltage * 0.004f); // Min: supercap + 0.4% target
        
        target_dc_voltage = max(target_dc_voltage - reduction_voltage, min_allowed);
        debugLog("⚠️ CORRENTE ALTA: Riduzione -" + String(reduction_voltage * 1000, 0) + "mV");
    }
    
    debugLog("✅ TENSIONE CONVERTITORE FLESSIBILE: " + String(target_dc_voltage, 3) + "V");
    debugLog("   Margine da supercap: +" + String((target_dc_voltage - supercap_v) * 1000, 0) + "mV");
    debugLog("   Margine da target: -" + String((target_voltage - target_dc_voltage) * 1000, 0) + "mV");
    debugLog("   Percentuale target: " + String((target_dc_voltage / target_voltage) * 100.0f, 1) + "%");
    
    return target_dc_voltage;
}

float SupercapCharger::calculateSafeVoltage(float supercap_voltage, float distance_to_target) {
    float safe_voltage;
    
    if (distance_to_target <= 0.1f) {
        // Ultra-vicino: solo 20mV sopra supercap
        safe_voltage = supercap_voltage + 0.02f;
        debugLog("🎯 TENSIONE ULTRA-SICURA: +" + String(0.02f * 1000, 0) + "mV");
    } else if (distance_to_target <= 0.2f) {
        // Molto vicino: solo 30mV sopra supercap
        safe_voltage = supercap_voltage + 0.03f;
        debugLog("🎯 TENSIONE MOLTO SICURA: +" + String(0.03f * 1000, 0) + "mV");
    } else if (distance_to_target <= 0.5f) {
        // Vicino: 50mV sopra supercap
        safe_voltage = supercap_voltage + 0.05f;
        debugLog("🎯 TENSIONE SICURA: +" + String(0.05f * 1000, 0) + "mV");
    } else if (distance_to_target <= 1.0f) {
        // Moderatamente lontano: 100mV sopra supercap
        safe_voltage = supercap_voltage + 0.1f;
        debugLog("🎯 TENSIONE MODERATA: +" + String(0.1f * 1000, 0) + "mV");
    } else {
        // Lontano: 200mV sopra supercap (max)
        safe_voltage = supercap_voltage + 0.2f;
        debugLog("🎯 TENSIONE NORMALE: +" + String(0.2f * 1000, 0) + "mV");
    }
    
    // LIMITE ASSOLUTO: Mai oltre target - 50mV
    float absolute_max = _config.target_voltage - 0.05f;
    if (safe_voltage > absolute_max) {
        safe_voltage = absolute_max;
        debugLog("🛡️ LIMITE ASSOLUTO APPLICATO: " + String(absolute_max, 3) + "V (target - 50mV)");
    }
    
    // LIMITE MINIMO: Mai sotto 8V
    safe_voltage = max(safe_voltage, _config.dcdc_min_voltage);
    
    return safe_voltage;
}

bool SupercapCharger::updateDCDCVoltageGradually(float target_voltage) {
    // *** CONTROLLO SICUREZZA GLOBALE PRIORITARIO ***
    if (!isSystemSafeToOperate()) {
        Serial.println("🔑 SICUREZZA: updateDCDCVoltageGradually() BLOCCATO - CHIAVE OFF");
        return false;
    }
    
    // *** LOG CRITICO: INGRESSO FUNZIONE ***
    Serial.println("🚨 INGRESSO updateDCDCVoltageGradually:");
    Serial.println("   target_voltage RICEVUTO: " + String(target_voltage, 3) + "V");
    Serial.println("   _status.converter_voltage: " + String(_status.converter_voltage, 3) + "V");
    Serial.println("   Se target_voltage è 11.526V invece di 11.762V, il bug è PRIMA!");
    
    VERBOSE_LOG("🔧 DCDC GRADUALE: Target=" + String(target_voltage, 2) + "V, Attuale=" + String(_status.converter_voltage, 2) + "V");
    
    if (!_status.dcdc_enabled) {
        return enableDCDCCharging(target_voltage);
    }
    
    float current_voltage = _status.converter_voltage;
    float voltage_diff = target_voltage - current_voltage;
    float supercap_voltage = _status.supercap_voltage;
    float config_target = _config.target_voltage; // Target dinamico
    
    debugLog("🔧 AGGIORNAMENTO GRADUALE FLESSIBILE:");
    debugLog("   Convertitore attuale: " + String(current_voltage, 3) + "V");
    debugLog("   Tensione richiesta: " + String(target_voltage, 3) + "V");
    debugLog("   Supercap: " + String(supercap_voltage, 3) + "V");
    debugLog("   Target config: " + String(config_target, 3) + "V");
    
    // *** CALCOLO PERCENTUALI PER LOGICA PROPORZIONALE ***
    float completion_percentage = (supercap_voltage / config_target) * 100.0f;
    float target_request_percentage = (target_voltage / config_target) * 100.0f;
    
    debugLog("   Completamento supercap: " + String(completion_percentage, 1) + "%");
    debugLog("   Richiesta convertitore: " + String(target_request_percentage, 1) + "% del target");
    
    // *** VERIFICHE DI SICUREZZA PROPORZIONALI ***
    
    // 1. VERIFICA ASSOLUTA: Permetti fino al limite nautico + gap sicuro
    // CORREZIONE CRITICA: Il limite del 99.8% bloccava il raggiungimento del target nautico
    // Nuovo limite: 101% per permettere gap necessario al raggiungimento di Vmax-450mV
    float absolute_max_percentage = 101.0f; // Aumentato per permettere target nautico
    float absolute_max = config_target * (absolute_max_percentage / 100.0f);
    if (target_voltage > absolute_max) {
        debugLog("🛑 LIMITE ASSOLUTO CORRETTO (" + String(absolute_max_percentage, 1) + "%): " + 
                String(target_voltage, 3) + "V → " + String(absolute_max, 3) + "V");
        debugLog("💡 PERMETTE RAGGIUNGIMENTO TARGET NAUTICO (Vmax-450mV)");
        target_voltage = absolute_max;
    }
    
    // 2. *** FIX CRITICO: ELIMINATO LIMITE MARGINE SUPERCAP CHE BLOCCA INCREMENTI ***
    // PROBLEMA: Questo limite impediva di incrementare oltre supercap + margine
    // SOLUZIONE: Il trucco nautico (11.550V) già protegge da overshoot
    
    // Solo per debug - mostra cosa sarebbe stato limitato
    float max_margin_percentage = 10.0f;
    float max_margin = config_target * (max_margin_percentage / 100.0f);
    float max_from_supercap = supercap_voltage + max_margin;
    if (target_voltage > max_from_supercap) {
        debugLog("🔍 INFO: Richiesta " + String(target_voltage, 3) + "V > limite teorico " + String(max_from_supercap, 3) + "V");
        debugLog("✅ PERMESSO: Trucco nautico (11.550V) protegge da overshoot");
        // NON LIMITARE - il trucco nautico protegge già
    }
    
    // 3. VERIFICA MINIMO HARDWARE
    if (target_voltage < _config.dcdc_min_voltage) {
        target_voltage = _config.dcdc_min_voltage;
        debugLog("🔧 LIMITE MINIMO HW: Impostato a " + String(_config.dcdc_min_voltage, 1) + "V");
    }
    
    // *** CALCOLO STEP PROPORZIONALE ***
    voltage_diff = target_voltage - current_voltage; // Ricalcola dopo le correzioni
    
    float step_percentage; // Step come percentuale del target
    
    // *** STRATEGIA LINEARE SEMPRE UNIFORME - RAMPA COSTANTE ***
    // Step fisso per garantire linearità perfetta in tutte le cariche
    float distance_from_vmax = config_target - supercap_voltage;
    
    debugLog("🚢 STRATEGIA LINEARE UNIFORME:");
    debugLog("   Vmax reale (target): " + String(config_target, 3) + "V");
    debugLog("   Supercap: " + String(supercap_voltage, 3) + "V");
    debugLog("   Distanza da Vmax: " + String(distance_from_vmax, 3) + "V");
    debugLog("   Trucco nautico: Ferma a Vmax-450mV = " + String(config_target - 0.45f, 3) + "V");
    
    // *** STEP ADATTIVO PER STACCO RAPIDO ***
    float step_size;
    String step_description;
    
    // Step più aggressivo in discesa per stacco rapido (stacco nautico)
    if (voltage_diff < 0) {
        step_size = 0.5f; // 500mV per discesa rapida (stacco nautico)
        step_description = "DISCESA RAPIDA NAUTICA";
    } else {
        step_size = 0.2f; // 200mV per salita sicura
        step_description = "SALITA SICURA";
    }
    
    debugLog("📈 STEP ADATTIVO: " + String(step_size, 1) + "V - " + step_description);
    debugLog("   Comportamento identico in tutte le cariche");
    debugLog("   Protetto da trucco nautico 450mV - Sicurezza garantita");
    
    // *** APPLICA STEP LIMITATO ***
    Serial.println("🚨 DEBUG STEP LIMITAZIONE:");
    Serial.println("   voltage_diff: " + String(voltage_diff, 3) + "V");
    Serial.println("   step_size: " + String(step_size, 3) + "V");
    Serial.println("   abs(voltage_diff): " + String(abs(voltage_diff), 3) + "V");
    Serial.println("   Test abs(voltage_diff) > step_size: " + String(abs(voltage_diff) > step_size ? "TRUE - LIMITA" : "FALSE - DIRETTO"));
    
    if (abs(voltage_diff) > step_size) {
        float step = (voltage_diff > 0) ? step_size : -step_size;
        float new_target = current_voltage + step;
        
        Serial.println("🛑 STEP LIMITATO ATTIVATO:");
        Serial.println("   Target originale: " + String(target_voltage, 3) + "V");
        Serial.println("   Current voltage: " + String(current_voltage, 3) + "V");
        Serial.println("   Step calcolato: " + String(step, 3) + "V");
        Serial.println("   Nuovo target limitato: " + String(new_target, 3) + "V");
        Serial.println("   ECCO IL BUG! Limita 11.762V a " + String(new_target, 3) + "V!");
        
        debugLog("📐 STEP PROPORZIONALE LIMITATO:");
        debugLog("   Da: " + String(current_voltage, 3) + "V");
        debugLog("   Step: " + String(step * 1000, 0) + "mV (" + String(step_percentage, 2) + "% target)");
        debugLog("   A: " + String(new_target, 3) + "V");
        debugLog("   (Target finale: " + String(target_voltage, 3) + "V)");
        
        target_voltage = new_target;
    } else {
        Serial.println("✅ STEP DIRETTO USATO:");
        Serial.println("   Target mantenuto: " + String(target_voltage, 3) + "V");
        debugLog("✅ STEP DIRETTO: Differenza " + String(voltage_diff * 1000, 0) + 
                "mV <= " + String(step_size * 1000, 0) + "mV");
    }
    
    Serial.println("🚨 FINALE STEP: target_voltage = " + String(target_voltage, 3) + "V");
    
    // *** ULTIMA VERIFICA FINALE CORRETTA ***
    // CORREZIONE CRITICA: Anche questo limite del 99.7% bloccava il target nautico
    // Nuovo limite: 101% per sicurezza ma permette raggiungimento obiettivo
    float final_limit_percentage = 101.0f; // Corretto per permettere target nautico
    float final_limit = config_target * (final_limit_percentage / 100.0f);
    if (target_voltage > final_limit) {
        debugLog("🛡️ VERIFICA FINALE CORRETTA (" + String(final_limit_percentage, 1) + "%): " + 
                String(target_voltage, 3) + "V → " + String(final_limit, 3) + "V");
        debugLog("💡 PERMETTE RAGGIUNGIMENTO TARGET NAUTICO");
        target_voltage = final_limit;
    }
    
    // *** APPLICA LA NUOVA TENSIONE ***
    if (_mcp_manager->setOutputVoltageByFormula(target_voltage)) {
        _status.converter_voltage = target_voltage;
        
        // Calcola margini per il log
        float margin_from_supercap = target_voltage - supercap_voltage;
        float margin_from_target = config_target - target_voltage;
        float converter_percentage = (target_voltage / config_target) * 100.0f;
        
        debugLog("✅ TENSIONE AGGIORNATA PROPORZIONALMENTE: " + String(target_voltage, 3) + "V");
        debugLog("   Margine da supercap: +" + String(margin_from_supercap * 1000, 0) + "mV");
        debugLog("   Margine da target: -" + String(margin_from_target * 1000, 0) + "mV");
        debugLog("   Percentuale target: " + String(converter_percentage, 1) + "%");
        
        return true;
    } else {
        debugLog("❌ ERRORE aggiornamento tensione MCP4161");
        return false;
    }
}

bool SupercapCharger::isSafeToIncreaseVoltage() {
    // *** CONTROLLI SICUREZZA ULTRA-RESTRITTIVI ***
    
    // 1. Non aumentare se corrente troppo alta (soglia dinamica)
    float general_current_limit = _config.max_charge_current * 0.75f; // Limite 75%
    if (_status.current_filtered > general_current_limit) { 
        debugLog("🛑 BLOCCO INCREMENTO: Corrente " + String(_status.current_filtered, 2) + "A > " + String(general_current_limit, 1) + "A (75% del limite)");
        return false;
    }
    
    // 2. *** CONTROLLO TEMPERATURA ANTI-INCENDIO (SOGLIA RIDOTTA) ***
    float temp_safety_limit = 50.0f; // 50°C - MOLTO RIDOTTO per sicurezza anti-incendio
    if (_status.temperature > temp_safety_limit) {
        debugLog("🛑🔥 BLOCCO INCREMENTO ANTI-INCENDIO: Temperatura " + String(_status.temperature, 1) + "°C > " + String(temp_safety_limit, 1) + "°C");
        return false;
    }
    
    // 3. *** PROTEZIONE PREVENTIVA OTTIMIZZATA PER APPLICAZIONI NAUTICHE (LIMITI DINAMICI) ***
    float distance_from_vmax = _config.target_voltage - _status.supercap_voltage;
    float distance_threshold = 0.1f; // 0.1V da Vmax - soglia sicurezza
    
    debugLog("🔍 CONTROLLO SICUREZZA NAUTICO (LIMITI DINAMICI):");
    debugLog("   Limite EEPROM: " + String(_config.max_charge_current, 1) + "A");
    debugLog("   Distanza da Vmax: " + String(distance_from_vmax, 3) + "V");
    
    if (distance_from_vmax <= 0.02f) {
        // Zona critica: ultimi 20mV - BLOCCO ASSOLUTO
        debugLog("🛑 BLOCCO CRITICO: Ultimi 20mV da Vmax (" + String(distance_from_vmax * 1000, 0) + "mV)");
        return false;
    } else if (distance_from_vmax <= 0.05f) {
        // Zona fine: ultimi 50mV - Corrente molto bassa (15% del limite)
        float fine_limit = _config.max_charge_current * 0.15f;
        if (_status.current_filtered > fine_limit) {
            debugLog("🛑 ZONA FINE: Corrente " + String(_status.current_filtered, 2) + "A > " + String(fine_limit, 1) + "A (ultimi 50mV)");
            return false;
        }
        debugLog("🔍 ZONA FINE: Corrente permessa " + String(_status.current_filtered, 2) + "A <= " + String(fine_limit, 1) + "A");
    } else if (distance_from_vmax <= distance_threshold) {
        // Zona rallentamento: 50mV-100mV da Vmax - Corrente moderata (40% del limite)
        float slow_limit = _config.max_charge_current * 0.40f;
        if (_status.current_filtered > slow_limit) {
            debugLog("🛑 ZONA RALLENTAMENTO: Corrente " + String(_status.current_filtered, 2) + "A > " + String(slow_limit, 1) + "A (0.05V-0.1V da Vmax)");
            return false;
        }
        debugLog("🐌 ZONA RALLENTAMENTO: Corrente permessa " + String(_status.current_filtered, 2) + "A <= " + String(slow_limit, 1) + "A");
    } else {
        // Zona veloce: più di 100mV da Vmax - Corrente alta permessa (100% del limite)
        float fast_limit = _config.max_charge_current;
        if (_status.current_filtered > fast_limit) {
            debugLog("🛑 ZONA VELOCE: Corrente " + String(_status.current_filtered, 2) + "A > " + String(fast_limit, 1) + "A (limite assoluto)");
            return false;
        }
        debugLog("🚀 ZONA VELOCE: Corrente permessa " + String(_status.current_filtered, 2) + "A <= " + String(fast_limit, 1) + "A");
    }
    
    // 4. Non aumentare se tensione supercap vicina al limite assoluto (soglia corretta per nautico)
    float nautical_safe_threshold = _config.target_voltage - 0.3f; // Target-300mV (consistente con trucco nautico)
    if (_status.supercap_voltage > nautical_safe_threshold) {
        debugLog("🛑 BLOCCO INCREMENTO CORRETTO: Supercap " + String(_status.supercap_voltage, 3) + "V > soglia nautica " + String(nautical_safe_threshold, 1) + "V");
        return false;
    }
    
    // 5. *** CONTROLLO VELOCITÀ CAMBIO TENSIONE ***
    debugLog("🚀 CONTROLLI VELOCITÀ DISABILITATI: Trucco nautico 450mV garantisce sicurezza");
    
    // 6. *** CONTROLLO MARGINE DC/DC ***
    if (_status.dcdc_enabled) {
        float dcdc_margin = _status.converter_voltage - _status.supercap_voltage;
        
        if (dcdc_margin > 3.0f && distance_from_vmax <= 1.0f) { // Sotto 1V da Vmax, margine max 3V
            debugLog("🛑 BLOCCO INCREMENTO: Margine DC/DC " + String(dcdc_margin, 1) + "V > 3.0V (zona <1V da Vmax)");
            return false;
        }
        if (dcdc_margin > 5.0f) { // Margine assoluto max 5V
            debugLog("🛑 BLOCCO INCREMENTO: Margine DC/DC " + String(dcdc_margin, 1) + "V > 5.0V (limite assoluto)");
            return false;
        }
    }
    
    float completion_percentage = (_status.supercap_voltage / _config.target_voltage) * 100.0f;
    
    debugLog("✅ INCREMENTO SICURO: Tutti i controlli superati");
    debugLog("   - Corrente: " + String(_status.current_filtered, 2) + "A <= " + String(general_current_limit,1) + "A");
    debugLog("   - Temperatura: " + String(_status.temperature, 1) + "°C <= " + String(_config.warning_temperature, 1) + "°C");
    debugLog("   - Distanza da Vmax: " + String(distance_from_vmax, 3) + "V");
    debugLog("   - Completamento: " + String(completion_percentage, 1) + "%");
    debugLog("   - Supercap: " + String(_status.supercap_voltage, 3) + "V");
    
    return true;
}

// === UTILITÀ ===

void SupercapCharger::filterCurrent(float new_current) {
    if (_status.current_filtered == 0.0f) {
        _status.current_filtered = new_current; // Prima lettura
    } else {
        // *** FILTRO ADATTIVO MIGLIORATO ***
        // Usa alpha dinamico basato su variazione corrente
        float current_change = fabs(new_current - _status.current_filtered);
        float adaptive_alpha = _config.current_filter_alpha;
        
        // Se cambio rapido, usa filtro più aggressivo per seguire transitori
        if (current_change > 2.0f) {
            adaptive_alpha = min(_config.current_filter_alpha * 3.0f, 0.5f);
            debugLog("🔄 FILTRO ADATTIVO: Cambio rapido " + String(current_change, 1) + "A, alpha=" + String(adaptive_alpha, 2));
        }
        
        // *** REIEZIONE SPIKE ***
        // Ignora valori anomali (spike > 50% rispetto al filtrato)
        float spike_threshold = _status.current_filtered * 0.5f;
        if (current_change > spike_threshold && spike_threshold > 1.0f) {
            debugLog("⚡ SPIKE CORRENTE RILEVATO: " + String(new_current, 1) + "A vs " + String(_status.current_filtered, 1) + "A - IGNORATO");
            return; // Mantieni valore filtrato precedente
        }
        
        // Media mobile esponenziale adattiva
        _status.current_filtered = (_status.current_filtered * (1.0f - adaptive_alpha)) + 
                                 (new_current * adaptive_alpha);
        
        // *** SATURAZIONE SICUREZZA ***
        _status.current_filtered = constrain(_status.current_filtered, 0.0f, _config.max_charge_current * 1.2f);
    }
}

bool SupercapCharger::isSolarAvailable() {
    // Convertitore DC/DC pull-up: Ingresso 3-30V → Uscita 12V fissi, 2A max
    return (_status.solar_voltage >= 3.0f) && (_status.solar_voltage <= 30.0f); // Range convertitore solare
}

PowerSource SupercapCharger::selectOptimalSource() {
    // *** CONTROLLO PRIORITARIO: CHIAVE ON/OFF ***
    bool system_safe = isSystemSafeToOperate();
    
    // *** SE CHIAVE OFF: SOLO SOLARE PERMESSO ***
    if (!system_safe) {
        if (isSolarAvailable()) {
            return SOURCE_SOLAR;
        }
        return SOURCE_NONE; // Nessuna fonte se solare non disponibile
    }
    
    // *** SE CHIAVE ON: SOLO BATTERIA E DC/DC PERMESSI - SOLARE ESCLUSO ***
    // LOGICA SEQUENZIALE CORRETTA:
    // 1. < precharge_voltage: BATTERIA ON, DCDC OFF (pre-carica sicura)
    // 2. ≥ precharge_voltage fino a Vmax-delta: BATTERIA OFF, DCDC ON (carica progressiva)
    // 3. Vmax-delta raggiunto: DCDC OFF, aspetta Vmin (isteresi)
    // 🚫 SOLARE: COMPLETAMENTE DISABILITATO CON CHIAVE ON
    
    float precharge_threshold = _config.precharge_voltage;  // Configurabile (default: 1.6V)
    float vmax_threshold = _config.target_voltage - 0.40f;  // Vmax - delta (es: 15.2V - 0.40V = 14.8V) - IMPOSTATO A 400mV
    
    // *** USA LETTURA DEDICATA PER DECISIONI CRITICHE ***
    float supercap_for_decision = getSupercapVoltageForDecision(CRITICAL_DECISION);
    Serial.println("🎯 DECISIONE BASATA SU: " + String(supercap_for_decision, 3) + "V (lettura accurata)");
    Serial.println("📺 DISPLAY MOSTRA: " + String(_status.supercap_voltage, 3) + "V (sotto carico)");
    
    // *** PRIORITÀ 1: BATTERIA per pre-carica iniziale (< precharge_voltage) ***
    Serial.println("📊 CONTROLLO BATTERIA: " + String(_status.battery_voltage, 2) + "V > " + String(_config.min_battery_voltage, 1) + "V ? " + (_status.battery_voltage > _config.min_battery_voltage ? "SÌ" : "NO"));
    Serial.println("📊 CONTROLLO SUPERCAP: " + String(supercap_for_decision, 3) + "V < " + String(precharge_threshold, 1) + "V ? " + (supercap_for_decision < precharge_threshold ? "SÌ" : "NO"));
    
    if (_status.battery_voltage > _config.min_battery_voltage && 
        supercap_for_decision < precharge_threshold) {
        Serial.println("✅ DECISIONE: BATTERIA (pre-carica iniziale <" + String(precharge_threshold, 1) + "V)");
        Serial.println("   📛 MOTIVO: Pre-carica molto bassa, usa batteria per sicurezza");
        Serial.println("   🔋 AZIONE: Usa batteria per pre-carica fino a " + String(precharge_threshold, 1) + "V");
        return SOURCE_BATTERY;
    }
    
    // *** PRIORITÀ 2: DCDC FASE INTERMEDIA (1.6V-8V) - FISSO A 8V ***
    const float DCDC_FIXED_PHASE_START = 1.6f;  // Inizio fase DC/DC fisso
    const float DCDC_FIXED_PHASE_END = 8.0f;    // Fine fase DC/DC fisso
    
    Serial.println("📊 CONTROLLO DCDC FASE INTERMEDIA: Batteria " + String(_status.battery_voltage, 2) + "V > " + String(_config.min_battery_voltage, 1) + "V ? " + (_status.battery_voltage > _config.min_battery_voltage ? "SÌ" : "NO"));
    Serial.println("📊 CONTROLLO DCDC FASE INTERMEDIA: Supercap " + String(supercap_for_decision, 3) + "V >= " + String(DCDC_FIXED_PHASE_START, 1) + "V ? " + (supercap_for_decision >= DCDC_FIXED_PHASE_START ? "SÌ" : "NO"));
    Serial.println("📊 CONTROLLO DCDC FASE INTERMEDIA: Supercap " + String(supercap_for_decision, 3) + "V < " + String(DCDC_FIXED_PHASE_END, 1) + "V ? " + (supercap_for_decision < DCDC_FIXED_PHASE_END ? "SÌ" : "NO"));
    
    if (_status.battery_voltage > _config.min_battery_voltage && 
        supercap_for_decision >= DCDC_FIXED_PHASE_START && 
        supercap_for_decision < DCDC_FIXED_PHASE_END) {
        Serial.println("✅ DECISIONE: DCDC FASE INTERMEDIA (1.6-8V con 8V fisso)");
        Serial.println("   📛 MOTIVO: Supercap " + String(supercap_for_decision, 3) + "V nella fase intermedia");
        Serial.println("   🔧 AZIONE: DC/DC fisso a 8V per eliminare gap eccessivo");
        return SOURCE_DC_CONV;
    }
    
    // *** PRIORITÀ 3: DCDC FASE PROGRESSIVA (≥8V fino a target nautico) ***
    Serial.println("📊 CONTROLLO DCDC FASE PROGRESSIVA: Batteria " + String(_status.battery_voltage, 2) + "V > " + String(_config.min_battery_voltage, 1) + "V ? " + (_status.battery_voltage > _config.min_battery_voltage ? "SÌ" : "NO"));
    Serial.println("📊 CONTROLLO DCDC FASE PROGRESSIVA: Supercap " + String(supercap_for_decision, 3) + "V >= " + String(DCDC_FIXED_PHASE_END, 1) + "V ? " + (supercap_for_decision >= DCDC_FIXED_PHASE_END ? "SÌ" : "NO"));
    Serial.println("📊 CONTROLLO DCDC FASE PROGRESSIVA: Supercap " + String(supercap_for_decision, 3) + "V < " + String(vmax_threshold, 1) + "V ? " + (supercap_for_decision < vmax_threshold ? "SÌ" : "NO"));
    
    if (_status.battery_voltage > _config.min_battery_voltage && 
        supercap_for_decision >= DCDC_FIXED_PHASE_END && 
        supercap_for_decision < vmax_threshold) {
        Serial.println("✅ DECISIONE: DCDC FASE PROGRESSIVA (≥8V carica normale)");
        Serial.println("   ✅ MOTIVO: Supercap " + String(supercap_for_decision, 3) + "V pronto per carica progressiva");
        Serial.println("   ⚡ AZIONE: DC/DC progressivo da 8V+ fino a target nautico");
        return SOURCE_DC_CONV;
    }
    
    // *** PRIORITÀ 4: TRUCCO NAUTICO se target nautico raggiunto ***
    // Se supercap raggiunge esattamente il target nautico, passa al trucco nautico
    if (supercap_for_decision >= vmax_threshold) {
        
        // *** CONTROLLO CRITICO: RESET DC/DC SOLO SE FLAG ISTERESI NON IMPOSTATI ***
        // Se i flag sono già impostati, NON resettare perché significa che il sistema
        // è già in MAINTAINING e non dovrebbe ripartire la carica
        if (!_status.vmax_reached_flag) {
            // Prima volta che raggiunge target nautico - resetta per ripartenza futura
            if (_status.converter_voltage > 0.0f) {
                Serial.println("🔄 RESET DC/DC: converter_voltage " + String(_status.converter_voltage, 3) + "V → 0V (ripartenza pulita da 8V)");
                _status.converter_voltage = 0.0f; // Reset per garantire ripartenza da 8V
            }
        } else {
            // Flag già impostati - sistema in MAINTAINING - NON toccare converter_voltage
            Serial.println("🛡️ PROTEZIONE: Flag isteresi attivi, NON reset converter_voltage");
            Serial.println("   vmax_reached_flag=TRUE → Sistema già in MAINTAINING");
            Serial.println("   💡 Mantiene stato per evitare ripartenze spurie");
        }
        
        Serial.println("✅ DECISIONE: TRUCCO NAUTICO (≥" + String(vmax_threshold, 1) + "V target nautico, attiva mantenimento)");
        return SOURCE_NONE; // Attiva trucco nautico/mantenimento
    }
    
    // *** FALLBACK: Nessuna condizione soddisfatta ***
    Serial.println("❌ DECISIONE: NESSUNA FONTE (nessuna condizione soddisfatta)");
    Serial.println("   Batteria insufficiente o condizioni non valide");
    Serial.println("   🚫 RICORDA: Solare ESCLUSO con chiave ON");
    
    return SOURCE_NONE;
}

float SupercapCharger::calculateEfficiency() {
    if (_status.charge_current < 0.1f || _status.battery_voltage < 1.0f) {
        return 0.0f;
    }
    
    float power_out = _status.supercap_voltage * _status.charge_current;
    float power_in = _status.battery_voltage * _status.charge_current * 1.1f; // Stima perdite convertitore
    
    if (power_in > 0) {
        return (power_out / power_in) * 100.0f;
    }
    
    return 0.0f;
}

void SupercapCharger::updateChargingStrategy() {
    // *** CONTROLLO SICUREZZA GLOBALE PRIORITARIO ***
    if (!isSystemSafeToOperate()) {
        // CHIAVE OFF: Gestione speciale solare + light sleep
        PowerSource optimal_source = selectOptimalSource();
        if (optimal_source == SOURCE_SOLAR) {
            // Abilita solare per mantenimento con chiave OFF
            if (!_status.solar_enabled) {
                changeState(CHARGER_CHARGING_SOLAR);
                enableSolarCharging();
                Serial.println("☀️ SOLARE ABILITATO per mantenimento (CHIAVE OFF)");
            }
        }
        return; // Non esegue altra logica con chiave OFF
    }
    
    // *** CONTROLLO ANTI-LOOP: VMAX REACHED FLAG CON TIMEOUT DI SICUREZZA ***
    if (_status.state == CHARGER_MAINTAINING && _status.vmax_reached_flag && !_status.charging_allowed) {
        // AGGIUNTO: Timeout di sicurezza per evitare blocco permanente
        static unsigned long maintaining_start_time = 0;
        static unsigned long last_strategy_block_log = 0;
        
        if (maintaining_start_time == 0) {
            maintaining_start_time = millis();
        }
        
        unsigned long maintaining_duration = millis() - maintaining_start_time;
        const unsigned long MAINTAINING_TIMEOUT = 300000; // 5 minuti timeout
        
        if (maintaining_duration > MAINTAINING_TIMEOUT) {
            debugLog("🚨 TIMEOUT MAINTAINING: 5 minuti in mantenimento senza scarica");
            debugLog("   Tensione attuale: " + String(_status.supercap_voltage, 3) + "V");
            debugLog("   Target VMin: " + String(_config.activation_voltage, 3) + "V");
            
            // *** BUG FIX: RISPETTA ISTERESI ANCHE CON TIMEOUT ***
            // Reset flag SOLO se tensione è effettivamente scesa a VMin
            if (_status.supercap_voltage <= _config.activation_voltage) {
                debugLog("   🔧 RESET FLAG: Tensione <= VMin, timeout valido");
                _status.vmax_reached_flag = false;
                _status.charging_allowed = true;
                maintaining_start_time = 0;
                
                Serial.println("✅ RESET FLAG ISTERESI: Timeout + VMin raggiunto");
                Serial.println("   Tensione: " + String(_status.supercap_voltage, 3) + "V <= VMin: " + String(_config.activation_voltage, 3) + "V");
                return; // Procedi con logica normale
            } else {
                debugLog("   🛡️ TIMEOUT IGNORATO: Tensione > VMin, mantieni isteresi");
                Serial.println("🚫 TIMEOUT IGNORATO: Tensione " + String(_status.supercap_voltage, 3) + "V > VMin " + String(_config.activation_voltage, 3) + "V");
                Serial.println("   💡 Isteresi rispettata: Aspetto scarica naturale a VMin");
                // Mantieni flag attivi e continua il blocco
            }
        }
        
        // Log ogni 30 secondi per spiegare perché strategia è bloccata
        if (millis() - last_strategy_block_log > 30000) {
            debugLog("🚨 UPDATECHARGINGSTRATEGY BLOCCATA: ISTERESI ATTIVA");
            debugLog("   Stato: MAINTAINING, vmax_reached_flag=TRUE, charging_allowed=FALSE");
            debugLog("   💡 Strategia riprenderà solo dopo VMin (" + String(_config.activation_voltage, 3) + "V)");
            debugLog("   ⏱️ Timeout in: " + String((MAINTAINING_TIMEOUT - maintaining_duration)/1000) + "s");
            debugLog("   🛡️ Protezione: Impedisce bypass accidentale dei flag di isteresi");
            last_strategy_block_log = millis();
        }
        return; // BLOCCO TOTALE della strategia
    } else {
        // Reset timer se non in maintaining con flag attivi
        static unsigned long maintaining_start_time = 0;
        maintaining_start_time = 0;
    }
    
    PowerSource optimal_source = selectOptimalSource();
    
    // *** 🚨 GESTIONE TRUCCO NAUTICO: SOURCE_NONE → MAINTAINING ***
    if (optimal_source == SOURCE_NONE && _status.state == CHARGER_CHARGING_DC_PROGRESSIVE) {
        Serial.println("🚨🚨🚨 TRUCCO NAUTICO ATTIVATO: SOURCE_NONE rilevato durante carica DC 🚨🚨🚨");
        Serial.println("   Causa: Supercap ≥14.2V con tolleranza (target nautico raggiunto)");
        Serial.println("   Azione: CHARGER_CHARGING_DC_PROGRESSIVE → CHARGER_MAINTAINING");
        changeState(CHARGER_MAINTAINING);
        Serial.println("✅ PASSAGGIO AL MANTENIMENTO COMPLETATO");
        return; // Importante: esce subito per non interferire con altre logiche
    }
    
    if (optimal_source != _status.active_source && optimal_source != SOURCE_NONE) {
        debugLog("Cambio fonte: " + String(_status.active_source) + " -> " + String(optimal_source));
        
        switch (optimal_source) {
            case SOURCE_BATTERY:
                changeState(CHARGER_PRE_CHARGING_MIN);
                // *** ABILITA EFFETTIVAMENTE LA BATTERIA ***
                enableBatteryCharging();
                Serial.println("🔋 BATTERIA ABILITATA per pre-carica");
                break;
            case SOURCE_DC_CONV:
                changeState(CHARGER_CHARGING_DC_PROGRESSIVE);
                // *** ABILITA DCDC SOLO SE NON GIÀ ATTIVO (PRESERVA TENSIONE CORRENTE) ***
                if (!_status.dcdc_enabled) {
                enableDCDCCharging(calculateOptimalDCDCVoltage());
                Serial.println("⚡ DCDC ABILITATO per carica progressiva");
                } else {
                    Serial.println("⚡ DCDC GIÀ ATTIVO: Tensione preservata " + String(_status.converter_voltage, 3) + "V");
                }
                break;
            case SOURCE_SOLAR:
                // *** CONTROLLO SICUREZZA: SOLARE SOLO CON CHIAVE OFF ***
                if (!isSystemSafeToOperate()) {
                    changeState(CHARGER_CHARGING_SOLAR);
                    enableSolarCharging();
                    Serial.println("☀️ SOLARE ABILITATO per mantenimento (CHIAVE OFF)");
                } else {
                    Serial.println("🚫 SOLARE BLOCCATO: Non permesso con CHIAVE ON");
                    Serial.println("   Uso fonte alternativa (BATTERIA o DC/DC)");
                    // Riseleziona fonte senza solare
                    PowerSource alternative_source = selectOptimalSource();
                    if (alternative_source != SOURCE_SOLAR && alternative_source != SOURCE_NONE) {
                        _status.active_source = alternative_source;
                        updateChargingStrategy(); // Richiama per attivare fonte corretta
                    }
                }
                break;
            default:
                break;
        }
    }
}

void SupercapCharger::changeState(ChargerState new_state) {
    if (_status.state == new_state) {
        return; // Nessun cambio necessario
    }
    
    // *** CONTROLLO SICUREZZA CRITICO: CHIAVE OFF ***
    // Se chiave OFF e tentiamo di andare in uno stato di carica, forza SYSTEM_DISABLED
    if (!isSystemSafeToOperate()) {
        if (new_state != CHARGER_SYSTEM_DISABLED && new_state != CHARGER_ERROR) {
            Serial.println("🔑 SICUREZZA CRITICA: Tentativo transizione con CHIAVE OFF!");
            Serial.println("   Transizione richiesta: " + getStateDescriptionForState(new_state));
            Serial.println("   FORZATO a CHARGER_SYSTEM_DISABLED");
            new_state = CHARGER_SYSTEM_DISABLED;
        }
    }
    
    // *** CONTROLLO FLAG ISTERESI GLOBALE - NESSUN BYPASS POSSIBILE ***
    if (new_state == CHARGER_CHARGING_DC_PROGRESSIVE && _status.vmax_reached_flag && !_status.charging_allowed) {
        debugLog("🚨 BLOCCO ISTERESI GLOBALE: Transizione a DC PROGRESSIVE bloccata!");
        debugLog("   VMax raggiunto, forzatura a MAINTAINING fino a VMin");
        debugLog("   vmax_reached_flag: " + String(_status.vmax_reached_flag ? "TRUE" : "FALSE"));
        debugLog("   charging_allowed: " + String(_status.charging_allowed ? "TRUE" : "FALSE"));
        Serial.println("🚨 BLOCCO ISTERESI: DC PROGRESSIVE → MAINTAINING (forzato)");
        new_state = CHARGER_MAINTAINING; // Forza mantenimento
    }

    ChargerState old_state = _status.state;
    
    // Verifica se la transizione è valida
    if (!isValidStateTransition(old_state, new_state)) {
        debugLog("❌ TRANSIZIONE NON VALIDA: " + getStateDescriptionForState(old_state) + " → " + getStateDescriptionForState(new_state));
        return;
    }
    
    // *** AGGIORNA WATCHDOG AL CAMBIO STATO ***
    _last_state_change_time = millis();
    
    Serial.println("=== TRANSIZIONE A " + String(getStateDescriptionForState(new_state).c_str()) + " ===");
    Serial.println("Stato precedente: " + String((int)old_state) + " (" + getStateDescriptionForState(old_state) + ")");
    Serial.println("Tensione supercap: " + String(_status.supercap_voltage, 3) + "V");
    Serial.println("Target voltage: " + String(_config.target_voltage, 1) + "V");
    
    // *** FIX BUG: NON LEGGERE ADC SE FONTI ATTIVE (LETTURA GIÀ FATTA IN selectOptimalSource) ***
    bool sources_active = _status.dcdc_enabled || _status.battery_enabled || _status.solar_enabled;
    float decision_voltage = 0.0f;
    
    if (sources_active) {
        decision_voltage = _status.supercap_voltage; // Usa l'ultimo valore noto
        Serial.println("⚠️ FONTI ATTIVE: Uso ultimo valore noto " + String(decision_voltage, 3) + "V (NO nuova lettura ADC)");
    } else {
        decision_voltage = getSupercapVoltageForDecision(CRITICAL_DECISION);
        Serial.println("🎯 FONTI SPENTE: Lettura ADC accurata " + String(decision_voltage, 3) + "V");
    }
    
    Serial.println("Condizione >= target: " + String(decision_voltage >= _config.target_voltage ? "TRUE" : "FALSE"));
    Serial.println("Tensione decisionale: " + String(decision_voltage, 3) + "V vs target " + String(_config.target_voltage, 1) + "V");
    Serial.println("================================");
    
    _status.state = new_state;
    _status.state_start_time = millis();

    // Se inizia un nuovo ciclo di carica progressiva, resetta il flag della stima
    if (new_state == CHARGER_CHARGING_DC_PROGRESSIVE) {
        _status.capacitance_estimated_this_cycle = false;
        debugLog("⚡️ Nuovo ciclo di carica DC: Flag stima capacità resettato.");
        }
    
    // *** IMPOSTAZIONE FLAG ISTERESI QUANDO ENTRO IN MAINTAINING ***
    // 🚨 CORREZIONE BUG: Imposta flag solo se EFFETTIVAMENTE raggiunto target nautico
    if (new_state == CHARGER_MAINTAINING && old_state == CHARGER_CHARGING_DC_PROGRESSIVE) {
        // Calcola target nautico dinamico
        float nautical_offset = 0.40f; // 400mV unificato con tutte le altre soglie
        float nautical_target = _config.target_voltage - nautical_offset;
        float current_voltage = getSupercapVoltageForDecision(CRITICAL_DECISION);
        
        // Imposta flag SOLO se effettivamente raggiunto target nautico
        if (current_voltage >= nautical_target) {
            Serial.println("🚢 TRUCCO NAUTICO COMPLETATO: Target nautico " + String(nautical_target, 3) + "V raggiunto (" + String(current_voltage, 3) + "V)");
            _status.vmax_reached_flag = true;
            _status.charging_allowed = false;
            
            Serial.println("🚨 FLAG ISTERESI IMPOSTATI AL COMPLETAMENTO TRUCCO NAUTICO:");
            Serial.println("   vmax_reached_flag = TRUE, charging_allowed = FALSE");
            Serial.println("   💡 Questo impedirà riattivazione immediata DC/DC fino a VMin");
        } else {
            Serial.println("⚠️ TRANSIZIONE A MAINTAINING SENZA TRUCCO NAUTICO:");
            Serial.println("   Tensione attuale: " + String(current_voltage, 3) + "V");
            Serial.println("   Target nautico: " + String(nautical_target, 3) + "V");
            Serial.println("   Mancano: " + String((nautical_target - current_voltage) * 1000, 0) + "mV");
            Serial.println("   💡 Flag isteresi NON impostati - può ricaricare normalmente");
            
            // NON impostare i flag - permettere ricarica normale
            // _status.vmax_reached_flag rimane come era
            // _status.charging_allowed rimane come era
        }
        
        // Spegni tutte le fonti quando entro in maintaining (comunque)
        disableAllSources();
        Serial.println("🔌 TUTTE LE FONTI DISABILITATE per mantenimento passivo");
    }
    
    // *** RESET FLAG CONTROLLO STATO DISABILITATO ***
    // Quando si esce dallo stato SYSTEM_DISABLED, resetta il flag per permettere nuovo riconoscimento
    if (old_state == CHARGER_SYSTEM_DISABLED && new_state != CHARGER_SYSTEM_DISABLED) {
        _first_disabled_entry_done = false;
        debugLog("🔄 RESET FLAG: _first_disabled_entry_done resettato per nuovo riconoscimento stato disabilitato");
    }
    
    debugLog("🔄 CAMBIO STATO: " + getStateDescriptionForState(old_state) + " → " + getStateDescriptionForState(new_state));
}

bool SupercapCharger::isValidStateTransition(ChargerState from_state, ChargerState to_state) {
    // Sempre possibile andare in errore o protezione
    if (to_state == CHARGER_ERROR || to_state == CHARGER_PROTECTION_ACTIVE) return true;
    
    // *** SEMPRE POSSIBILE ANDARE IN SISTEMA DISABILITATO (CHIAVE OFF) ***
    if (to_state == CHARGER_SYSTEM_DISABLED) return true;
    
    // Da errore/protezione solo a standby
    if (from_state == CHARGER_ERROR || from_state == CHARGER_PROTECTION_ACTIVE) {
        return (to_state == CHARGER_STANDBY);
    }
    
    // *** DA SISTEMA DISABILITATO SOLO A STANDBY (QUANDO CHIAVE TORNA ON) ***
    if (from_state == CHARGER_SYSTEM_DISABLED) {
        return (to_state == CHARGER_STANDBY);
    }
    
    // Altre transizioni logiche
    switch (from_state) {
        case CHARGER_STANDBY:
            return (to_state == CHARGER_PRE_CHARGING_MIN || to_state == CHARGER_CHARGING_DC_PROGRESSIVE || to_state == CHARGER_CHARGING_SOLAR);
            
        case CHARGER_PRE_CHARGING_MIN:
            return (to_state == CHARGER_CHARGING_DC_PROGRESSIVE || to_state == CHARGER_STANDBY);
            
        case CHARGER_CHARGING_DC_PROGRESSIVE:
            return (to_state == CHARGER_MAINTAINING || to_state == CHARGER_CHARGING_SOLAR || to_state == CHARGER_STANDBY);
            
        case CHARGER_CHARGING_SOLAR:
            return (to_state == CHARGER_MAINTAINING || to_state == CHARGER_CHARGING_DC_PROGRESSIVE || to_state == CHARGER_STANDBY);
            
        case CHARGER_MAINTAINING: {
            bool result = (to_state == CHARGER_STANDBY || to_state == CHARGER_PRE_CHARGING_MIN || to_state == CHARGER_CHARGING_DC_PROGRESSIVE || to_state == CHARGER_CHARGING_SOLAR);
            Serial.println("🔍🔍🔍 === DEBUG TRANSIZIONE MAINTAINING ===");
            Serial.println("   Da: MAINTAINING");
            Serial.println("   A: " + getStateDescriptionForState(to_state) + " (" + String((int)to_state) + ")");
            Serial.println("   PRE_CHARGING_MIN incluso: " + String(to_state == CHARGER_PRE_CHARGING_MIN ? "SÌ" : "NO"));
            Serial.println("   Transizione valida: " + String(result ? "SÌ" : "NO"));
            Serial.println("===============================================");
            return result;
        }
            
        default:
            return false;
    }
}

// === INTERFACCIA PUBBLICA ===

const ChargerStatus& SupercapCharger::getStatus() const {
    return _status;
}

const ChargerConfig& SupercapCharger::getConfig() const {
    return _config;
}

String SupercapCharger::getStateDescription() const {
    switch (_status.state) {
        case CHARGER_STANDBY: return "Standby";
        case CHARGER_PRE_CHARGING_MIN: return "Pre-carica min";
        case CHARGER_CHARGING_DC_PROGRESSIVE: return "Carica DC prog";
        case CHARGER_CHARGING_SOLAR: return "Carica solare";
        case CHARGER_MAINTAINING: return "Mantenimento";
        case CHARGER_ERROR: return "Errore";
        case CHARGER_PROTECTION_ACTIVE: return "Protezione on";
        case CHARGER_SYSTEM_DISABLED: return "Chiave OFF";
        default: return "Sconosciuto";
    }
}

String SupercapCharger::getStateDescriptionForState(ChargerState state) const {
    switch (state) {
        case CHARGER_STANDBY: return "Standby";
        case CHARGER_PRE_CHARGING_MIN: return "Pre-carica min";
        case CHARGER_CHARGING_DC_PROGRESSIVE: return "Carica DC prog";
        case CHARGER_CHARGING_SOLAR: return "Carica solare";
        case CHARGER_MAINTAINING: return "Mantenimento";
        case CHARGER_ERROR: return "Errore";
        case CHARGER_PROTECTION_ACTIVE: return "Protezione on";
        case CHARGER_SYSTEM_DISABLED: return "Chiave OFF";
        default: return "Sconosciuto";
    }
}

String SupercapCharger::getErrorDescription() const {
    switch (_status.error) {
        case ERROR_NONE: return "Nessun errore";
        case ERROR_OVERCURRENT: return "Sovracorrente";
        case ERROR_OVERVOLTAGE_SUPERCAP: return "Sovratensione supercondensatori";
        case ERROR_OVERTEMPERATURE: return "Sovratemperatura";
        case ERROR_UNDERVOLTAGE_BATTERY: return "Sottotensione batteria";
        case ERROR_ADC_FAILURE: return "Errore ADC";
        case ERROR_MCP4161_FAILURE: return "Errore MCP4161";
        case ERROR_HARDWARE_FAILURE: return "Errore hardware";
        default: return "Errore sconosciuto";
    }
}

uint32_t SupercapCharger::getEstimatedTimeToComplete() const {
    if (!_charging_active || _status.state == CHARGER_MAINTAINING) {
        return 0;
    }
    
    float voltage_remaining = _config.target_voltage - _status.supercap_voltage;
    if (voltage_remaining <= 0) return 0;
    
    // Stima basata su stato attuale e corrente media
    switch (_status.state) {
        case CHARGER_PRE_CHARGING_MIN: {
            float precharge_remaining = _config.precharge_voltage - _status.supercap_voltage;
            uint32_t precharge_time = (precharge_remaining / _config.precharge_voltage) * PRECHARGE_ESTIMATED_TIME;
            return precharge_time + DCDC_CHARGE_ESTIMATED_TIME;
        }
        
        case CHARGER_CHARGING_DC_PROGRESSIVE:
        case CHARGER_CHARGING_SOLAR: {
            if (_status.current_filtered > 1.0f) {
                // Stima basata su corrente attuale (molto approssimativa)
                float capacitance = _config.capacitance; // F (valore da EEPROM)
                uint32_t estimated = (voltage_remaining * capacitance) / _status.current_filtered;
                return min(estimated, DCDC_CHARGE_ESTIMATED_TIME);
            } else {
                return DCDC_CHARGE_ESTIMATED_TIME;
            }
        }
        
        default:
            return 0;
    }
}

float SupercapCharger::getChargePercentage() const {
    if (_config.target_voltage <= 0) return 0.0f;
    
    float percentage = (_status.supercap_voltage / _config.target_voltage) * 100.0f;
    return constrain(percentage, 0.0f, 100.0f);
}

float SupercapCharger::getChargeCurrent() const {
    // Restituisce la corrente solo se una fonte è attiva
    if (_status.active_source != SOURCE_NONE && _charging_active) {
        return _status.charge_current;
    }
    return 0.0f;
}

bool SupercapCharger::performSelfTest() {
    debugLog("Avvio autodiagnostica...");
    
    // Test ADC
    ADCManager::ADCValues test_adc = ADCManager::readAllChannels(true);
    if (test_adc.voltage[0] < 0.1f && test_adc.voltage[2] < 0.1f && test_adc.voltage[3] < 0.1f) {
        debugLog("ERRORE: Tutti i valori ADC sono zero");
        return false;
    }
    
    // Test MCP4161
    if (!_mcp_manager->setOutputVoltageByFormula(10.0f)) {
        debugLog("ERRORE: Test MCP4161 fallito");
        return false;
    }
    
    // Test GPIO
    pinMode(PIN_ON_BATT, OUTPUT);
    pinMode(PIN_ON_DC, OUTPUT);
    pinMode(PIN_ON_SOLAR, OUTPUT);
    
    debugLog("Autodiagnostica completata con successo");
    return true;
}

bool SupercapCharger::resetErrors() {
    debugLog("Reset errori e tentativo recovery");
    
    disableAllSources();
    _status.error = ERROR_NONE;
    _charging_active = false;
    
    // Rilegge sensori
    readSensors();
    
    // Tenta recovery
    if (performSelfTest()) {
        changeState(CHARGER_STANDBY);
        debugLog("Recovery completato con successo");
        return true;
    } else {
        changeState(CHARGER_ERROR);
        debugLog("Recovery fallito");
        return false;
    }
}


bool SupercapCharger::attemptProtectionRecovery() {
    debugLog("Tentativo recovery automatico da protezione");
    
    // Disabilita tutto
    disableAllSources();
    delay(1000);
    
    // Rilegge sensori
    readSensors();
    
    // Verifica se condizioni sono migliorate
    bool recovery_possible = true;
    
    switch (_status.error) {
        case ERROR_OVERCURRENT:
            recovery_possible = (_status.charge_current < _config.protection_current - 2.0f);
            break;
            
        case ERROR_OVERVOLTAGE_SUPERCAP:
            // *** SUPERPROTEZIONE: NON SI RIATTIVA FINO A VMIN ***
            // Cambiata logica: deve scendere fino a VMin invece che solo sotto VMax
            recovery_possible = (_status.supercap_voltage <= _config.activation_voltage);
            if (recovery_possible) {
                debugLog("🔄 SUPERPROTEZIONE RECOVERY: Tensione " + String(_status.supercap_voltage, 3) + "V <= VMin " + String(_config.activation_voltage, 1) + "V");
                debugLog("   ✅ SICUREZZA RIPRISTINATA: Riavvio sistema consentito");
            } else {
                debugLog("🛡️ SUPERPROTEZIONE ATTIVA: " + String(_status.supercap_voltage, 3) + "V > VMin " + String(_config.activation_voltage, 1) + "V");
                debugLog("   ⏳ ATTESA: Sistema rimane spento fino a VMin");
            }
            break;
            
        case ERROR_OVERTEMPERATURE:
            recovery_possible = (_status.temperature < _config.max_temperature - 5.0f);
            break;
            
        case ERROR_UNDERVOLTAGE_BATTERY:
            recovery_possible = (_status.battery_voltage > _config.min_battery_voltage + 0.5f) || isSolarAvailable();
            break;
            
        default:
            recovery_possible = true;
            break;
    }
    
    if (recovery_possible) {
        _status.error = ERROR_NONE;
        debugLog("Recovery automatico riuscito");
        return true;
    } else {
        debugLog("Condizioni per recovery non ancora soddisfatte");
        return false;
    }
}

void SupercapCharger::updateDisplay() {
    // Implementazione dipende dal display specifico utilizzato
    // Placeholder per compatibilità
}

void SupercapCharger::debugLog(const String& message) {
    CHARGER_DEBUG_INFO(message);
}

// === METODI PUBBLICI AGGIUNTIVI ===

bool SupercapCharger::setTargetVoltage(float voltage) {
    if (voltage < 5.0f || voltage > 24.0f) {
        debugLog("ERRORE: Tensione target " + String(voltage, 1) + "V fuori dai limiti [5.0-24.0]V");
        return false;
    }
    
    _config.target_voltage = voltage;
    debugLog("Nuova tensione target: " + String(voltage, 1) + "V");
    return true;
}

bool SupercapCharger::forceSource(PowerSource source) {
    debugLog("Forzatura fonte: " + String(source));
    
    _auto_source_selection = false;
    
    switch (source) {
        case SOURCE_BATTERY:
            return enableBatteryCharging();
        case SOURCE_DC_CONV:
            return enableDCDCCharging(calculateOptimalDCDCVoltage());
        case SOURCE_SOLAR:
            return enableSolarCharging();
        case SOURCE_NONE:
            disableAllSources();
            return true;
        default:
            return false;
    }
}

void SupercapCharger::setAutoSourceSelection(bool enabled) {
    _auto_source_selection = enabled;
    debugLog("Selezione automatica fonte: " + String(enabled ? "abilitata" : "disabilitata"));
}

// RIMOSSO: setClientConfiguration e getClientConfiguration 
// Ora si usano solo valori dinamici da EEPROM (Vmin/Vmax)

bool SupercapCharger::updateConfig(const ChargerConfig& config) {
    debugLog("🔧 AGGIORNAMENTO CONFIGURAZIONE SISTEMA");
    
    // Verifica validità parametri
    if (config.target_voltage < 5.0f || config.target_voltage > 15.0f) {
        debugLog("❌ ERRORE: Tensione target " + String(config.target_voltage, 1) + "V fuori dai limiti [5.0-15.0]V");
        return false;
    }
    
    if (config.activation_voltage < 5.0f || config.activation_voltage > 15.0f) {
        debugLog("❌ ERRORE: Tensione attivazione " + String(config.activation_voltage, 1) + "V fuori dai limiti [5.0-15.0]V");
        return false;
    }
    
    if (config.activation_voltage >= config.target_voltage) {
        debugLog("❌ ERRORE: Tensione attivazione >= tensione target");
        return false;
    }
    
    if (config.max_charge_current < 0.5f || config.max_charge_current > 25.0f) {
        debugLog("❌ ERRORE: Corrente massima " + String(config.max_charge_current, 1) + "A fuori dai limiti [0.5-25.0]A");
        return false;
    }
    
    // Salva configurazione precedente per log
    ChargerConfig old_config = _config;
    
    // Aggiorna configurazione
    _config = config;
    
    // Aggiorna anche i limiti di protezione derivati
    _config.protection_current = config.max_charge_current * 0.9f;   // 90% della corrente max
    _config.emergency_current = config.max_charge_current * 1.25f;   // 125% della corrente max
    _config.max_supercap_voltage = config.target_voltage + 0.5f;     // +0.5V di margine
    
    debugLog("✅ CONFIGURAZIONE AGGIORNATA:");
    debugLog("   Tensione ON: " + String(old_config.activation_voltage, 2) + "V → " + String(_config.activation_voltage, 2) + "V");
    debugLog("   Tensione OFF: " + String(old_config.target_voltage, 2) + "V → " + String(_config.target_voltage, 2) + "V");
    debugLog("   Corrente max: " + String(old_config.max_charge_current, 1) + "A → " + String(_config.max_charge_current, 1) + "A");
    
    debugLog("🛡️ LIMITI PROTEZIONE RICALCOLATI:");
    debugLog("   Protezione corrente: " + String(_config.protection_current, 1) + "A");
    debugLog("   Emergenza corrente: " + String(_config.emergency_current, 1) + "A");
    debugLog("   Max tensione supercap: " + String(_config.max_supercap_voltage, 1) + "V");
    
    // Se il sistema è attivo, applica i nuovi limiti immediatamente
    if (_charging_active) {
        debugLog("⚡ SISTEMA ATTIVO: Applicazione immediata nuovi limiti");
        
        // Se la nuova tensione target è più bassa di quella attuale, ferma la carica
        if (_config.target_voltage < _status.supercap_voltage) {
            debugLog("🛑 NUOVO TARGET SOTTO TENSIONE ATTUALE: Passaggio a mantenimento");
            changeState(CHARGER_MAINTAINING);
        }
        
        // Se la corrente attuale supera il nuovo limite, riduci immediatamente
        if (_status.charge_current > _config.max_charge_current) {
            debugLog("🔧 CORRENTE SOPRA NUOVO LIMITE: Riduzione tensione DC/DC");
            if (_status.dcdc_enabled) {
                float safe_voltage = _status.supercap_voltage + 0.5f;
                safe_voltage = min(safe_voltage, _config.target_voltage - 0.5f);
                updateDCDCVoltageGradually(safe_voltage);
            }
        }
    }
    
    debugLog("✅ AGGIORNAMENTO CONFIGURAZIONE COMPLETATO");
    return true;
}

// === DIAGNOSTICA TENSIONE REALE SUPERCAP ===

bool SupercapCharger::isDiagnosticNeeded() {
    if (!_diagnostics_enabled) return false;
    
    unsigned long now = millis();
    
    // *** RIMOSSA LETTURA FORZATA ALL'AVVIO ***
    // Ora aspetta il normale intervallo di 10 secondi
    
    // Lettura periodica ogni _diagnostic_interval (10 secondi)
    if (now - _last_diagnostic_reading > _diagnostic_interval) {
        debugLog("⏰ DIAGNOSTICA PROGRAMMATA: " + String((now - _last_diagnostic_reading)/1000) + "s dall'ultima lettura");
        return true;
    }
    
    // Lettura extra SOLO se tensioni MOLTO diverse (soglia aumentata)
    float voltage_diff = abs(_status.supercap_voltage - _real_supercap_voltage);
    if (voltage_diff > 5.0f && _real_supercap_voltage > 0.1f) {
        debugLog("⚠️ DIVERGENZA TENSIONI ELEVATA: Carico=" + String(_status.supercap_voltage, 2) + "V, Reale=" + String(_real_supercap_voltage, 2) + "V");
        debugLog("   Differenza " + String(voltage_diff, 1) + "V > 5V → Diagnostica extra");
        return true;
    }
    
    return false;
}

bool SupercapCharger::performDiagnosticReading() {
    if (!_diagnostics_enabled) return false;
    
    unsigned long now = millis();
    
    // Inizio fase diagnostica
    if (!_diagnostic_in_progress) {
        debugLog("🔍 INIZIO LETTURA DIAGNOSTICA - Disconnessione temporanea...");
        
        // *** DEBUG EXTRA: STATO PRIMA DELLA DISCONNESSIONE ***
        ADCManager::ADCValues pre_disconnect = ADCManager::readAllChannels(true);
        debugLog("📊 PRE-DISCONNESSIONE:");
        debugLog("   RAW ADC[3]: " + String(pre_disconnect.raw[3]) + " → " + String(pre_disconnect.voltage[3], 3) + "V");
        debugLog("   GPIO prima: DC=" + String(digitalRead(PIN_ON_DC)) + 
                 ", Solar=" + String(digitalRead(PIN_ON_SOLAR)) + 
                 ", Batt=" + String(digitalRead(PIN_ON_BATT)));
        
        // Salva stato corrente
        _loaded_supercap_voltage = _status.supercap_voltage;
        
        // DISCONNETTI TUTTE LE FONTI per lettura a vuoto
        bool dc_was_enabled = _status.dcdc_enabled;
        bool solar_was_enabled = _status.solar_enabled;
        bool battery_was_enabled = _status.battery_enabled;
        
        if (dc_was_enabled) {
            disableDCDCCharging();
            debugLog("   💡 DC/DC disabilitato per diagnostica");
        }
        if (solar_was_enabled) {
            disableSolarCharging();
            debugLog("   ☀️ Solare disabilitato per diagnostica");
        }
        if (battery_was_enabled) {
            disableBatteryCharging();
            debugLog("   🔋 Batteria disabilitata per diagnostica");
        }
        
        // *** DEBUG EXTRA: VERIFICA DISCONNESSIONE ***
        debugLog("📊 POST-DISCONNESSIONE IMMEDIATA:");
        debugLog("   GPIO dopo: DC=" + String(digitalRead(PIN_ON_DC)) + 
                 ", Solar=" + String(digitalRead(PIN_ON_SOLAR)) + 
                 ", Batt=" + String(digitalRead(PIN_ON_BATT)));
        
        // Lettura immediata dopo disconnessione
        ADCManager::ADCValues post_disconnect = ADCManager::readAllChannels(true);
        debugLog("   RAW ADC[3] immediato: " + String(post_disconnect.raw[3]) + " → " + String(post_disconnect.voltage[3], 3) + "V");
        debugLog("   Differenza immediata: " + String(pre_disconnect.voltage[3] - post_disconnect.voltage[3], 3) + "V");
        
        _diagnostic_in_progress = true;
        _diagnostic_disconnect_start = now;
        return false; // Non completato ancora
    }
    
    // Fase disconnessa - attesa stabilizzazione
    if (now - _diagnostic_disconnect_start < _diagnostic_disconnect_time) {
        // *** DEBUG EXTRA: MONITORAGGIO DURANTE STABILIZZAZIONE ***
        static unsigned long last_stabilization_log = 0;
        if (millis() - last_stabilization_log > 50) { // Ogni 50ms durante stabilizzazione
            last_stabilization_log = millis();
            ADCManager::ADCValues stabilizing = ADCManager::readAllChannels(true);
            debugLog("⏳ STABILIZZAZIONE (" + String(now - _diagnostic_disconnect_start) + "ms): RAW=" + 
                     String(stabilizing.raw[3]) + " → " + String(stabilizing.voltage[3], 3) + "V");
        }
        return false; // Aspetta stabilizzazione
    }
    
    // LETTURA TENSIONE REALE SENZA CARICO
    debugLog("📏 LETTURA TENSIONE REALE A VUOTO...");
    
    // *** DEBUG EXTRA: LETTURE MULTIPLE CON DETTAGLI ***
    float voltage_sum = 0.0f;
    const int num_readings = 5;
    
    debugLog("📊 LETTURE MULTIPLE A VUOTO:");
    for (int i = 0; i < num_readings; i++) {
        ADCManager::ADCValues adc_values = ADCManager::readAllChannels(true);
        float current_voltage = adc_values.voltage[3]; // PIN_ADC_SUPERCAP
        voltage_sum += current_voltage;
        
        debugLog("   Lettura " + String(i+1) + ": RAW=" + String(adc_values.raw[3]) + 
                 " → " + String(current_voltage, 3) + "V");
        
        delay(10); // Piccola pausa tra letture
    }
    
    _real_supercap_voltage = voltage_sum / num_readings;
    _last_diagnostic_reading = now;
    
    debugLog("✅ TENSIONE REALE MISURATA: " + String(_real_supercap_voltage, 3) + "V (media di " + String(num_readings) + " letture)");
    debugLog("📊 CONFRONTO DIAGNOSTICO:");
    debugLog("   - Con carico: " + String(_loaded_supercap_voltage, 3) + "V");
    debugLog("   - A vuoto: " + String(_real_supercap_voltage, 3) + "V");
    
    // Analisi risultato
    float voltage_diff = _loaded_supercap_voltage - _real_supercap_voltage;
    debugLog("🔍 ANALISI CARICO:");
    debugLog("   - Differenza: " + String(voltage_diff, 3) + "V");
    
    if (abs(voltage_diff) > 2.0f) {
        debugLog("🎯 CARICO ELETTRONICO RILEVATO!");
        debugLog("   Differenza " + String(voltage_diff, 1) + "V indica carico non-supercap");
        debugLog("   Il sistema userà la tensione a vuoto (" + String(_real_supercap_voltage, 3) + "V) per le decisioni");
        
        // Imposta tensione corretta per la logica iniziale
        _status.supercap_voltage = _real_supercap_voltage;
        
    } else if (abs(voltage_diff) < 0.5f) {
        debugLog("🔋 SUPERCAP REALI RILEVATI!");
        debugLog("   Differenza " + String(voltage_diff, 1) + "V indica veri supercondensatori");
        debugLog("   Tensione stabile: " + String(_real_supercap_voltage, 3) + "V");
        
        // Usa la tensione rilevata
        _status.supercap_voltage = _real_supercap_voltage;
        
    } else {
        debugLog("❓ CARICO MISTO RILEVATO!");
        debugLog("   Differenza " + String(voltage_diff, 1) + "V indica carico parzialmente capacitivo");
        debugLog("   Usando tensione a vuoto per sicurezza: " + String(_real_supercap_voltage, 3) + "V");
        
        // Per sicurezza, usa tensione a vuoto
        _status.supercap_voltage = _real_supercap_voltage;
    }
    
    // *** DECISIONE STRATEGIA BASATA SU TENSIONE REALE ***
    debugLog("🧠 DECISIONE STRATEGIA BASATA SU TENSIONE REALE:");
    if (_status.supercap_voltage < _config.precharge_voltage) {
        debugLog("   Tensione " + String(_status.supercap_voltage, 3) + "V < " + String(_config.precharge_voltage, 1) + "V");
        debugLog("   → STRATEGIA: Pre-carica da batteria necessaria");
    } else if (_status.supercap_voltage < _config.activation_voltage) {
        debugLog("   Tensione " + String(_status.supercap_voltage, 3) + "V < " + String(_config.activation_voltage, 1) + "V");
        debugLog("   → STRATEGIA: Carica DC/DC progressiva");
    } else {
        debugLog("   Tensione " + String(_status.supercap_voltage, 3) + "V >= " + String(_config.activation_voltage, 1) + "V");
        debugLog("   → STRATEGIA: Mantenimento o completamento carica");
    }
    
    // Reset flag diagnostica
    _diagnostic_in_progress = false;
    
    // *** MODALITÀ DEBUG: NON RIATTIVARE NESSUNA FONTE ***
    debugLog("🛑 MODALITÀ DEBUG: Nessuna fonte verrà riattivata");
    debugLog("   Sistema rimane in osservazione pura");
    
    return true; // Diagnostica completata
}



void SupercapCharger::forceDiagnosticReading() {
    debugLog("🔧 FORZATURA LETTURA DIAGNOSTICA richiesta");
    _last_diagnostic_reading = 0; // Reset timestamp per forzare lettura
    _diagnostic_in_progress = false; // Reset stato se in corso
    
    // Esegui immediatamente
    if (performDiagnosticReading()) {
        debugLog("✅ FORZATURA COMPLETATA - Tensione reale: " + String(_real_supercap_voltage, 2) + "V");
    } else {
        debugLog("⏳ FORZATURA INIZIATA - Disconnessione in corso...");
    }
}

// === GESTIONE PARAMETRI SUPERCAP DA WEB INTERFACE ===

bool SupercapCharger::updateSupercapParameters(float min_voltage, float max_voltage, float max_current, float capacitance) {
    Serial.println("⚙️ ================ INIZIO updateSupercapParameters ================");
    Serial.println("⚙️ Timestamp: " + String(millis()) + "ms");
    Serial.println("⚙️ PARAMETRI WEB RICEVUTI:");
    Serial.println("    Min Voltage: " + String(min_voltage, 3) + "V");
    Serial.println("    Max Voltage: " + String(max_voltage, 3) + "V");
    Serial.println("    Max Current: " + String(max_current, 3) + "A");
    Serial.println("    Capacitance: " + String(capacitance, 1) + "F");
    
    debugLog("🌐 AGGIORNAMENTO PARAMETRI SUPERCAP DA WEB:");
    debugLog("   Min: " + String(min_voltage, 2) + "V");
    debugLog("   Max: " + String(max_voltage, 2) + "V");
    debugLog("   Corrente: " + String(max_current, 1) + "A");
    debugLog("   Capacità: " + String(capacitance, 0) + "F");
    
    // Crea struttura configurazione per storage
    SupercapConfig storage_config;
    storage_config.min_voltage = min_voltage;
    storage_config.max_voltage = max_voltage;
    storage_config.max_current = max_current;
    storage_config.capacitance = capacitance;
    
    // Salva in EEPROM usando la funzione corretta
    Serial.println("⚙️ SALVATAGGIO IN EEPROM...");
    if (!saveSupercapConfig(storage_config)) {
        Serial.println("⚙️ ❌ ERRORE: saveSupercapConfig fallito");
        debugLog("❌ ERRORE: Impossibile salvare parametri in EEPROM");
        Serial.println("⚙️ ================ FINE updateSupercapParameters ERROR ================");
        return false;
    }
    Serial.println("⚙️ ✅ EEPROM: Salvataggio completato");
    
    // Aggiorna configurazione attiva del sistema di ricarica
    _config.activation_voltage = min_voltage;    // Tensione di riattivazione
    _config.target_voltage = max_voltage;        // Tensione target (spegnimento)
    _config.max_charge_current = max_current;    // Corrente massima
    
    // Aggiorna anche i limiti di protezione basati sulla nuova corrente
    _config.protection_current = max_current * 0.9f;   // 90% della corrente max
    _config.emergency_current = max_current * 1.25f;   // 125% della corrente max
    _config.max_supercap_voltage = max_voltage + 0.5f; // +0.5V di margine
    
    Serial.println("⚙️ AGGIORNAMENTO CONFIGURAZIONE ATTIVA...");
    Serial.println("⚙️ ✅ CONFIGURAZIONE ATTIVA AGGIORNATA:");
    Serial.println("    Tensione ON: " + String(_config.activation_voltage, 3) + "V");
    Serial.println("    Tensione OFF: " + String(_config.target_voltage, 3) + "V");
    Serial.println("    Corrente max: " + String(_config.max_charge_current, 3) + "A");
    Serial.println("    Protezione corrente: " + String(_config.protection_current, 3) + "A");
    
    debugLog("✅ PARAMETRI AGGIORNATI E SALVATI");
    debugLog("   Configurazione attiva aggiornata:");
    debugLog("   - Tensione ON: " + String(_config.activation_voltage, 2) + "V");
    debugLog("   - Tensione OFF: " + String(_config.target_voltage, 2) + "V");
    debugLog("   - Corrente max: " + String(_config.max_charge_current, 1) + "A");
    debugLog("   - Protezione corrente: " + String(_config.protection_current, 1) + "A");
    
    // **CORREZIONE CRITICA**: Configura il potenziometro MCP4161 per la protezione sovracorrente
    if (_mcp_manager) {
        debugLog("🔧 CONFIGURAZIONE HARDWARE: Impostazione protezione sovracorrente MCP4161");
        
        // *** AGGIORNAMENTO LIMITE VMAX DINAMICO ***
        _mcp_manager->setMaxVoltageLimit(max_voltage);
        debugLog("⚙️ MCP4161: Limite Vmax dinamico aggiornato a " + String(max_voltage, 1) + "V (da EEPROM)");
        
        // Usa _config.protection_current (90% di max_current) per la protezione hardware
        bool mcp_success = _mcp_manager->setOverCurrentProtection(_config.protection_current);
        
        if (mcp_success) {
            debugLog("✅ MCP4161: Protezione sovracorrente impostata a " + String(_config.protection_current, 1) + "A");
        } else {
            debugLog("❌ MCP4161: ERRORE nell'impostazione protezione sovracorrente!");
        }
        
        // Debug: Calcola e mostra il valore Rtrim teorico
        float vitrim = 0.230f + (0.023f * _config.protection_current);
        float denominator = ((2.0f - vitrim) / 30.6f) - (vitrim / 22.1f);
        float rtrim_theoretical = vitrim / denominator;
        
        debugLog("📊 CALCOLO TEORICO RTRIM:");
        debugLog("   - Corrente protezione: " + String(_config.protection_current, 1) + "A");
        debugLog("   - Rtrim teorico: " + String(rtrim_theoretical, 1) + " kΩ");
        debugLog("   - Rtrim teorico: " + String(rtrim_theoretical * 1000.0f, 0) + " Ω");
    } else {
        debugLog("❌ MCP4161 Manager non disponibile per configurazione hardware!");
    }
    
    // **AGGIUNTA CRITICA**: Ricarica la configurazione per applicare i nuovi valori
    Serial.println("⚙️ RICARICAMENTO CONFIGURAZIONE...");
    loadSupercapParametersFromStorage();
    debugLog("🔄 CONFIGURAZIONE RICARICATA - Nuovi valori attivi");
    
    // Se il sistema è in carica DC/DC, aggiorna il target immediatamente
    if (_charging_active && _status.state == CHARGER_CHARGING_DC_PROGRESSIVE) {
        Serial.println("⚙️ ⚡ Sistema in carica - Target aggiornato immediatamente");
        debugLog("⚡ Sistema in carica DC/DC - Aggiornamento target immediato");
        // Il nuovo target sarà applicato nel prossimo ciclo della macchina a stati
    }
    
    Serial.println("⚙️ ================ FINE updateSupercapParameters SUCCESS ================");
    return true;
}

bool SupercapCharger::loadSupercapParametersFromStorage() {
    debugLog("📂 CARICAMENTO PARAMETRI SUPERCAP DA STORAGE...");
    
    // *** LOG FORZATO CON Serial.println PER BYPASSARE DEBUG SYSTEM ***
    Serial.println("=== LOG FORZATO EEPROM ===");
    
    // *** DEBUG DETTAGLIATO: VERIFICA STATO EEPROM ***
    bool eeprom_valid = isSupercapConfigured();
    debugLog("🔍 VERIFICA EEPROM:");
    debugLog("   - Configurazione valida: " + String(eeprom_valid ? "SI" : "NO"));
    Serial.println("EEPROM valida: " + String(eeprom_valid ? "SI" : "NO"));
    
    SupercapConfig storage_config = getSupercapConfigWithDefaults();
    
    // *** LOG DETTAGLIATO VALORI RAW DALLA EEPROM ***
    debugLog("📋 VALORI RAW CARICATI DA EEPROM:");
    debugLog("   - Min voltage (raw): " + String(storage_config.min_voltage, 3) + "V");
    debugLog("   - Max voltage (raw): " + String(storage_config.max_voltage, 3) + "V");
    debugLog("   - Max current (raw): " + String(storage_config.max_current, 3) + "A");
    debugLog("   - Capacitance (raw): " + String(storage_config.capacitance, 1) + "F");
    
    // *** LOG FORZATO VALORI EEPROM ***
    Serial.println("VALORI RAW EEPROM:");
    Serial.println("  Min voltage: " + String(storage_config.min_voltage, 3) + "V");
    Serial.println("  Max voltage: " + String(storage_config.max_voltage, 3) + "V");
    Serial.println("  Max current: " + String(storage_config.max_current, 3) + "A");
    Serial.println("  Capacitance: " + String(storage_config.capacitance, 1) + "F");
    
    // *** VERIFICA VALIDITÀ VALORI ***
    bool values_valid = true;
    if (storage_config.min_voltage < 5.0f || storage_config.min_voltage > 24.0f) {
        debugLog("⚠️ VALORE INVALIDO: Min voltage " + String(storage_config.min_voltage, 2) + "V fuori range [5.0-24.0]V");
        values_valid = false;
    }
    if (storage_config.max_voltage < 5.0f || storage_config.max_voltage > 24.0f) {
        debugLog("⚠️ VALORE INVALIDO: Max voltage " + String(storage_config.max_voltage, 2) + "V fuori range [5.0-24.0]V");
        values_valid = false;
    }
    if (storage_config.max_current < 0.5f || storage_config.max_current > 25.0f) {
        debugLog("⚠️ VALORE INVALIDO: Max current " + String(storage_config.max_current, 2) + "A fuori range [0.5-25.0]A");
        values_valid = false;
    }
    if (storage_config.min_voltage >= storage_config.max_voltage) {
        debugLog("⚠️ VALORE INVALIDO: Min voltage >= Max voltage");
        values_valid = false;
    }
    if (storage_config.capacitance < 100.0f || storage_config.capacitance > 10000.0f) {
        debugLog("⚠️ VALORE INVALIDO: Capacitance " + String(storage_config.capacitance, 0) + "F fuori range [100-10000]F");
        values_valid = false;
    }
    
    debugLog("🔍 VALIDITÀ VALORI EEPROM: " + String(values_valid ? "VALIDI" : "INVALIDI"));
    
    // *** APPLICAZIONE VALORI ALLA CONFIGURAZIONE ATTIVA ***
    debugLog("🔧 APPLICAZIONE VALORI ALLA CONFIGURAZIONE:");
    
    // Salva valori precedenti per confronto
    float old_activation = _config.activation_voltage;
    float old_target = _config.target_voltage;
    float old_current = _config.max_charge_current;
    float old_capacitance = _config.capacitance;
    
    // Aggiorna configurazione attiva
    _config.activation_voltage = storage_config.min_voltage;
    _config.target_voltage = storage_config.max_voltage;
    _config.max_charge_current = storage_config.max_current;
    _config.capacitance = storage_config.capacitance;
    
    // Aggiorna anche i limiti di protezione basati sulla corrente
    _config.protection_current = storage_config.max_current * 0.9f;
    _config.emergency_current = storage_config.max_current * 1.25f;
    _config.max_supercap_voltage = storage_config.max_voltage + 0.5f;
    
    debugLog("📊 CONFRONTO VALORI (PRIMA → DOPO):");
    debugLog("   - Tensione ON: " + String(old_activation, 2) + "V → " + String(_config.activation_voltage, 2) + "V");
    debugLog("   - Tensione OFF: " + String(old_target, 2) + "V → " + String(_config.target_voltage, 2) + "V");
    debugLog("   - Corrente max: " + String(old_current, 1) + "A → " + String(_config.max_charge_current, 1) + "A");
    debugLog("   - Capacitance: " + String(old_capacitance, 0) + "F → " + String(_config.capacitance, 0) + "F");
    
    debugLog("🛡️ LIMITI PROTEZIONE CALCOLATI:");
    debugLog("   - Protezione corrente (90%): " + String(_config.protection_current, 1) + "A");
    debugLog("   - Emergenza corrente (125%): " + String(_config.emergency_current, 1) + "A");
    debugLog("   - Max tensione supercap: " + String(_config.max_supercap_voltage, 1) + "V");
    
    // *** RISULTATO FINALE ***
    if (eeprom_valid && values_valid) {
        debugLog("✅ PARAMETRI CARICATI DA EEPROM CON SUCCESSO:");
    } else {
        debugLog("⚙️ PARAMETRI DEFAULT APPLICATI (EEPROM non valida o valori corrotti):");
    }
    
    debugLog("📋 CONFIGURAZIONE FINALE ATTIVA:");
    debugLog("   - Tensione ON (riattivazione): " + String(_config.activation_voltage, 2) + "V");
    debugLog("   - Tensione OFF (spegnimento): " + String(_config.target_voltage, 2) + "V");
    debugLog("   - Corrente massima: " + String(_config.max_charge_current, 1) + "A");
    debugLog("   - Capacità supercap: " + String(storage_config.capacitance, 0) + "F");
    debugLog("   - Protezione corrente: " + String(_config.protection_current, 1) + "A");
    debugLog("   - Emergenza corrente: " + String(_config.emergency_current, 1) + "A");
    
    // **CORREZIONE CRITICA**: Configura il potenziometro MCP4161 all'avvio
    if (_mcp_manager && (eeprom_valid && values_valid)) {
        debugLog("🔧 CONFIGURAZIONE MCP4161 ALL'AVVIO:");
        
        // *** AGGIORNAMENTO LIMITE VMAX DINAMICO ALL'AVVIO ***
        _mcp_manager->setMaxVoltageLimit(_config.target_voltage);
        debugLog("⚙️ MCP4161: Limite Vmax dinamico impostato a " + String(_config.target_voltage, 1) + "V (da EEPROM all'avvio)");
        
        // Configura la protezione sovracorrente usando i valori dall'EEPROM
        bool mcp_init_success = _mcp_manager->setOverCurrentProtection(_config.protection_current);
        
        if (mcp_init_success) {
            debugLog("✅ MCP4161 INIZIALIZZATO: Protezione sovracorrente " + String(_config.protection_current, 1) + "A");
            
            // Calcola il valore Rtrim teorico per verifica
            float vitrim = 0.230f + (0.023f * _config.protection_current);
            float denominator = ((2.0f - vitrim) / 30.6f) - (vitrim / 22.1f);
            float rtrim_theoretical = vitrim / denominator;
            
            debugLog("📊 VERIFICA RTRIM ALL'AVVIO:");
            debugLog("   - Corrente protezione: " + String(_config.protection_current, 1) + "A");
            debugLog("   - Rtrim aspettato: " + String(rtrim_theoretical, 1) + " kΩ");
            debugLog("   🔍 MISURA CON MULTIMETRO: Dovresti leggere circa " + String(rtrim_theoretical, 1) + " kΩ");
        } else {
            debugLog("❌ MCP4161 INIT FAILED: Protezione sovracorrente NON configurata!");
            debugLog("   ⚠️ ATTENZIONE: Sistema potrebbe operare senza limitazione corrente!");
        }
    } else if (!_mcp_manager) {
        debugLog("❌ MCP4161 Manager non disponibile all'avvio");
    } else {
        debugLog("⚙️ EEPROM non valida - MCP4161 manterrà impostazioni di default");
    }
    
    return eeprom_valid && values_valid;
}

// *** WATCHDOG ANTI-LOOP INFINITO ***
// Definizione costante
const float SupercapCharger::MIN_VOLTAGE_CHANGE = 0.05f;

/**
 * @brief Controlla il watchdog anti-loop e resetta se necessario
 * @return true se tutto OK, false se è stato necessario un reset
 */
bool SupercapCharger::checkChargerWatchdog() {
    unsigned long current_time = millis();
    bool reset_needed = false;
    String reset_reason = "";
    
    // *** CONTROLLO 1: Timeout cambio stato ***
    if (current_time - _last_state_change_time > WATCHDOG_STATE_TIMEOUT) {
        reset_needed = true;
        reset_reason = "TIMEOUT_STATO (5min senza cambio stato)";
    }
    
    // *** CONTROLLO 2: Timeout cambio tensione ***
    if (current_time - _last_voltage_change_time > WATCHDOG_VOLTAGE_TIMEOUT) {
        reset_needed = true;
        reset_reason = "TIMEOUT_TENSIONE (3min senza progressi)";
    }
    
    // *** CONTROLLO 3: Decisioni consecutive identiche ***
    if (_consecutive_same_decisions > MAX_CONSECUTIVE_DECISIONS) {
        reset_needed = true;
        reset_reason = "LOOP_DECISIONI (" + String(_consecutive_same_decisions) + " decisioni identiche)";
    }
    
    if (reset_needed) {
        _watchdog_reset_count++;
        Serial.println("🚨🚨🚨 WATCHDOG CHARGER ATTIVATO! 🚨🚨🚨");
        Serial.println("   - Motivo: " + reset_reason);
        Serial.println("   - Reset #" + String(_watchdog_reset_count));
        Serial.println("   - Tempo dall'ultimo stato: " + String((current_time - _last_state_change_time) / 1000) + "s");
        Serial.println("   - Tempo dall'ultimo cambio V: " + String((current_time - _last_voltage_change_time) / 1000) + "s");
        Serial.println("   - Decisioni consecutive: " + String(_consecutive_same_decisions));
        
        // *** RESET SICURO DEL CHARGER ***
        resetChargerSafely();
        return false;
    }
    
    return true;
}

/**
 * @brief Reset sicuro del charger in caso di loop infinito
 */
void SupercapCharger::resetChargerSafely() {
    Serial.println("🔄 ESECUZIONE RESET SICURO CHARGER...");
    
    // 1. Spegni tutto immediatamente
    disableAllSources();
    digitalWrite(PIN_ON_DC, LOW);
    
    // 2. Reset stato interno
    changeState(CHARGER_IDLE);
    _charging_active = false;
    _dcdc_initialized = false;
    _dcdc_enabled = false;
    
    // 3. Reset variabili watchdog
    _last_state_change_time = millis();
    _last_voltage_change_time = millis();
    _consecutive_same_decisions = 0;
    _last_decision_voltage = 0.0f;
    
    // 4. Attesa stabilizzazione
    delay(2000);
    
    // 5. Riavvia carica se necessario
    float current_voltage = getRealSupercapVoltage();
    // *** FIX CRITICO WATCHDOG: USA SOGLIA NAUTICA CORRETTA ***
    // Bug originale: usava activation_voltage (13.5V Vmin) - SBAGLIATO!
    // Correzione: usa target nautico per permettere ripartenza corretta
    float restart_threshold = _config.target_voltage - 0.6f; // Target-600mV per ripartenza sicura
    Serial.println("🔄 RIAVVIO AUTOMATICO CARICA DOPO RESET WATCHDOG");
    Serial.println("   Tensione: " + String(current_voltage, 3) + "V <= Vmin: " + String(restart_threshold, 3) + "V");
    if (current_voltage <= restart_threshold) {
        delay(1000);
        startCharging();
    } else {
        Serial.println("🔄 NO RIAVVIO: Tensione " + String(current_voltage, 3) + "V > Vmin " + String(_config.activation_voltage, 3) + "V");
        Serial.println("   ⏳ Attesa naturale fino al raggiungimento di Vmin");
    }
    
    Serial.println("✅ RESET SICURO COMPLETATO");
}

/**
 * @brief Aggiorna i contatori del watchdog
 */
void SupercapCharger::updateWatchdogCounters(float current_voltage, float target_voltage) {
    unsigned long current_time = millis();
    
    // Controlla se c'è stato un cambio significativo di tensione
    static float last_logged_voltage = 0.0f;
    if (abs(current_voltage - last_logged_voltage) > MIN_VOLTAGE_CHANGE) {
        _last_voltage_change_time = current_time;
        last_logged_voltage = current_voltage;
    }
    
    // Controlla decisioni consecutive
    if (abs(target_voltage - _last_decision_voltage) < 0.01f) {
        _consecutive_same_decisions++;
    } else {
        _consecutive_same_decisions = 0;
        _last_decision_voltage = target_voltage;
    }
}

/**
 * @brief Controllo di sicurezza globale - BLOCCA TUTTO SE CHIAVE OFF
 * @return false se chiave OFF (blocca operazione), true se chiave ON (continua)
 */
bool SupercapCharger::isSystemSafeToOperate() {
    // *** CONTROLLO SICUREZZA ASSOLUTO: CHIAVE OFF ***
    if (!checkSystemEnableCondition()) {
        // CHIAVE OFF RILEVATA - SPEGNIMENTO IMMEDIATO E BLOCCO TOTALE
        static unsigned long last_safety_log = 0;
        if (millis() - last_safety_log > 3000) { // Log ogni 3 secondi
            Serial.println("🔑 === SICUREZZA GLOBALE: CHIAVE OFF RILEVATA ===");
            Serial.println("🚨 BLOCCO TOTALE: Tutte le operazioni di ricarica VIETATE");
            Serial.println("🔧 SPEGNIMENTO FORZATO: DC/DC e batteria OFF, solo solare ON");
            last_safety_log = millis();
        }
        
        // SPEGNIMENTO IMMEDIATO HARDWARE
        digitalWrite(PIN_ON_DC, LOW);       // DC/DC OFF
        digitalWrite(PIN_ON_BATT, LOW);     // Batteria OFF  
        digitalWrite(PIN_ON_SOLAR, LOW);    // Solare ON (LOW = ON per questo pin)
        
        // AGGIORNAMENTO STATO SOFTWARE
        _status.dcdc_enabled = false;
        _status.battery_enabled = false;
        _status.solar_enabled = true;
        _status.active_source = SOURCE_SOLAR;
        _charging_active = false;
        
        // FORZA STATO DISABLED
        if (_status.state != CHARGER_SYSTEM_DISABLED) {
            _status.state = CHARGER_SYSTEM_DISABLED;
        }
        
        return false; // *** BLOCCO TOTALE ***
    }
    
    return true; // Sistema sicuro, può operare
}

float SupercapCharger::calculateProgressiveCurrent(float supercap_voltage, float dcdc_voltage) {
    /**
     * @brief Calcola la corrente progressiva basata sul gap di tensione per proteggere il diodo
     * 
     * STRATEGIA RAMPA CORRENTE:
     * - Gap > 4V:   2A (protezione massima diodo)
     * - Gap 3-4V:   5A (carica sicura)
     * - Gap 2-3V:   8A (carica moderata)  
     * - Gap 1-2V:  12A (carica normale)
     * - Gap 0.5-1V: 13A (carica veloce - ridotta per evitare surriscaldamento)
     * - Gap < 0.5V: 15A (corrente massima - limitata a 15A)
     * 
     * @param supercap_voltage Tensione attuale del supercap
     * @param dcdc_voltage Tensione impostata del DC/DC
     * @return Corrente sicura per il gap attuale
     */
    
    float gap = dcdc_voltage - supercap_voltage;
    float progressive_current;
    
    if (gap > 4.0f) {
        progressive_current = 3.0f;   // BOOTSTRAP ACCELERATO - Protezione diodo con gap enorme
    } else if (gap > 3.0f) {
        progressive_current = 5.0f;   // SICURO - Gap alto ma gestibile
    } else if (gap > 1.5f) {         // RIDOTTO DA 2.0f A 1.5f per accelerare bootstrap
        progressive_current = 8.0f;   // MODERATO - Gap medio
    } else if (gap > 1.0f) {
        progressive_current = 12.0f;  // NORMALE - Gap ridotto
    } else if (gap > 0.5f) {
        progressive_current = 13.0f;  // VELOCE - Gap piccolo (ridotto da 16A a 13A)
    } else {
        progressive_current = _config.max_charge_current; // MASSIMO - Gap trascurabile (ora limitato a 15A)
    }
    
    // Limita comunque al massimo configurato
    progressive_current = min(progressive_current, _config.max_charge_current);
    
    // === AGGIUNTA LIMITAZIONE PERCENTUALE BASATA SU LIVELLO DI CARICA ===
    // Calcola la percentuale di carica attuale
    float charge_percentage = (supercap_voltage / _config.target_voltage) * 100.0f;
    float percentage_factor = 1.0f; // Fattore di riduzione percentuale
    
    // Applica riduzione progressiva della corrente in base al livello di carica
    if (charge_percentage > 95.0f) {
        percentage_factor = 0.15f; // 15% del max a >95% carica
    } else if (charge_percentage > 90.0f) {
        percentage_factor = 0.25f; // 25% del max a >90% carica
    } else if (charge_percentage > 85.0f) {
        percentage_factor = 0.40f; // 40% del max a >85% carica
    } else if (charge_percentage > 80.0f) {
        percentage_factor = 0.55f; // 55% del max a >80% carica
    } else if (charge_percentage > 75.0f) {
        percentage_factor = 0.70f; // 70% del max a >75% carica
    } else if (charge_percentage > 70.0f) {
        percentage_factor = 0.85f; // 85% del max a >70% carica
    }
    // Sotto 70% carica: nessuna riduzione (100% della corrente gap-based)
    
    // Applica il fattore percentuale alla corrente calcolata
    progressive_current *= percentage_factor;
    
    // Minimo assoluto per garantire funzionamento (anche con riduzione percentuale)
    progressive_current = max(progressive_current, 0.5f);
    
    debugLog("📊 CALCOLO CORRENTE PROGRESSIVA:");
    debugLog("   Gap: " + String(gap, 1) + "V");
    debugLog("   Corrente base (gap): " + String(progressive_current / percentage_factor, 1) + "A");
    debugLog("   Carica: " + String(charge_percentage, 1) + "%");
    debugLog("   Fattore percentuale: " + String(percentage_factor * 100, 0) + "%");
    debugLog("   Corrente finale: " + String(progressive_current, 1) + "A");
    debugLog("   Max config: " + String(_config.max_charge_current, 1) + "A");
    
    return progressive_current;
}

// === METODI LETTURA INTELLIGENTE TENSIONE SUPERCAP ===

float SupercapCharger::getSupercapVoltageForDecision(DecisionType decision_type) {
    // *** CACHE TEMPORANEAMENTE DISABILITATO - SOLO LETTURE ACCURATE ***
    // *** FIX EMERGENCY: Elimina completamente cache per debug macchina a stati ***
    
    switch(decision_type) {
        case CRITICAL_DECISION:
            debugLog("🎯 DECISIONE CRITICA: Lettura accurata SEMPRE (CACHE DISABILITATO)");
            return getSupercapVoltageAccurate(50); // 50ms disconnessione
            
        case PROTECTION_CHECK:
            debugLog("🛡️ PROTEZIONE: Lettura accurata SEMPRE (CACHE DISABILITATO)");
            return getSupercapVoltageAccurate(100); // 100ms per protezioni
            
        case FINE_TUNING:
            debugLog("📊 FINE TUNING: Lettura accurata RIDOTTA (RIDUCE RIPPLE)");
            return getSupercapVoltageAccurate(10); // 10ms per fine tuning - RIDOTTO PER MINIMIZZARE RIPPLE
            
        case DISPLAY_UPDATE:
            debugLog("📺 DISPLAY: Lettura accurata ogni 10s (CACHE DISABILITATO)");
            // Lettura accurata limitata per display (max ogni 10 secondi)
            static unsigned long last_display_accurate = 0;
            if (millis() - last_display_accurate > 10000) {
                last_display_accurate = millis();
                float accurate_value = getSupercapVoltageAccurate(30);
                debugLog("📺 DISPLAY: Aggiornamento accurato " + String(accurate_value, 3) + "V");
                return accurate_value;
            } else {
                // Usa l'ultimo valore noto tra le letture accurate
                debugLog("📺 DISPLAY: Uso valore veloce " + String(_status.supercap_voltage, 3) + "V");
                return _status.supercap_voltage;
            }
            
        default:
            debugLog("⚠️ DEFAULT: Lettura accurata (CACHE DISABILITATO)");
            return getSupercapVoltageAccurate(50);
    }
    
    // *** TUTTO IL CODICE CACHE È COMMENTATO/ELIMINATO ***
    /*
    // CACHE DISABILITATO TEMPORANEAMENTE
    bool use_cache = false;
    float cache_voltage = 0.0f;
    
    try {
        SensorCache cached_data = SensorCacheManager::getFreshData(2000);
        if (cached_data.adcValid && cached_data.supercapVoltage > 0.1f) {
            cache_voltage = cached_data.supercapVoltage;
            use_cache = true;
        }
    } catch (...) {
        // Cache non disponibile
    }
    */
}

float SupercapCharger::getSupercapVoltageFast() {
    // Lettura veloce sotto carico per feedback continuo
    // Usa il valore già disponibile senza interruzioni
    VERBOSE_LOG("⚡ FAST: Tensione sotto carico " + String(_status.supercap_voltage, 3) + "V");
    return _status.supercap_voltage;
}

float SupercapCharger::getSupercapVoltageAccurate(unsigned long disconnect_time_ms) {
    if (!canPerformAccurateReading()) {
        debugLog("⚠️ ACCURATE: Lettura accurata non sicura ora, uso veloce");
        return getSupercapVoltageFast();
    }
    
    debugLog("🔍 ACCURATE: Disconnessione " + String(disconnect_time_ms) + "ms per lettura precisa");
    
    // *** SALVA STATO CORRENTE ***
    bool dc_was_enabled = _status.dcdc_enabled;
    bool solar_was_enabled = _status.solar_enabled;
    bool battery_was_enabled = _status.battery_enabled;
    float voltage_before = _status.supercap_voltage;
    float dcdc_voltage_before = _status.converter_voltage; // SALVA TENSIONE DC/DC CORRENTE
    
    unsigned long start_time = millis();
    
    // *** DISCONNETTI TUTTE LE FONTI ***
    if (dc_was_enabled) {
        disableDCDCCharging();
        VERBOSE_LOG("🔍 ACCURATE: DC/DC disabilitato");
    }
    if (solar_was_enabled) {
        disableSolarCharging();
        VERBOSE_LOG("🔍 ACCURATE: Solare disabilitato");
    }
    if (battery_was_enabled) {
        disableBatteryCharging();
        VERBOSE_LOG("🔍 ACCURATE: Batteria disabilitata");
    }
    
    // *** ATTESA STABILIZZAZIONE OTTIMIZZATA ***
    delay(disconnect_time_ms);
    
    // *** LETTURA MULTIPLA PER PRECISIONE ***
    float voltage_sum = 0.0f;
    const int num_readings = 3; // Ridotto da 5 a 3 per velocità
    
    VERBOSE_LOG("📏 ACCURATE: " + String(num_readings) + " letture per precisione");
    for (int i = 0; i < num_readings; i++) {
        ADCManager::ADCValues adc_values = ADCManager::readAllChannels(true);
        voltage_sum += adc_values.voltage[3]; // PIN_ADC_SUPERCAP
        if (i < num_readings - 1) delay(5); // Mini-pausa tra letture
    }
    
    float accurate_voltage = voltage_sum / num_readings;
    
    // *** RIATTIVA IMMEDIATAMENTE LE FONTI ***
    if (dc_was_enabled) {
        // PRESERVA TENSIONE DC/DC CORRENTE - NON SOVRASCRIVERE!
        enableDCDCCharging(dcdc_voltage_before);
        VERBOSE_LOG("🔄 ACCURATE: DC/DC riattivato con tensione preservata " + String(dcdc_voltage_before, 3) + "V");
    }
    if (solar_was_enabled) {
        enableSolarCharging();
        VERBOSE_LOG("🔄 ACCURATE: Solare riattivato");
    }
    if (battery_was_enabled) {
        enableBatteryCharging();
        VERBOSE_LOG("🔄 ACCURATE: Batteria riattivata");
    }
    
    unsigned long total_time = millis() - start_time;
    float voltage_difference = accurate_voltage - voltage_before;
    
    debugLog("✅ LETTURA ACCURATA COMPLETATA:");
    debugLog("   Tempo totale: " + String(total_time) + "ms");
    debugLog("   Prima (carico): " + String(voltage_before, 3) + "V");
    debugLog("   Dopo (reale): " + String(accurate_voltage, 3) + "V");
    debugLog("   Differenza: " + String(voltage_difference * 1000, 0) + "mV");
    
    // Aggiorna anche il cache diagnostico se la differenza è significativa
    if (abs(voltage_difference) > 0.2f) {
        _real_supercap_voltage = accurate_voltage;
        _last_diagnostic_reading = millis();
        debugLog("📊 CACHE AGGIORNATO: Differenza significativa rilevata");
    }
    
    return accurate_voltage;
}

bool SupercapCharger::canPerformAccurateReading() {
    // *** CONTROLLI SICUREZZA PER LETTURA ACCURATA ***
    
    // 1. Non durante protezioni attive
    if (_protection_active) {
        debugLog("🛑 ACCURATE: Protezioni attive, lettura non sicura");
        return false;
    }
    
    // 2. Non se temperatura troppo alta (priorità cooling)
    if (_status.temperature > 60.0f) {
        debugLog("🛑 ACCURATE: Temperatura " + String(_status.temperature, 1) + "°C troppo alta");
        return false;
    }
    
    // 3. Non se corrente molto alta (interruzione pericolosa)
    if (_status.charge_current > 10.0f) {
        debugLog("🛑 ACCURATE: Corrente " + String(_status.charge_current, 1) + "A troppo alta");
        return false;
    }
    
    // 4. Non troppo frequente (max ogni 2 secondi)
    static unsigned long last_accurate_reading = 0;
    unsigned long now = millis();
    if (now - last_accurate_reading < 2000) {
        debugLog("🛑 ACCURATE: Troppo frequente, ultima " + String((now - last_accurate_reading)/1000.0f, 1) + "s fa");
        return false;
    }
    last_accurate_reading = now;
    
    // 5. Non se sistema in fase critica di avvio
    if (_status.state == CHARGER_PRE_CHARGING_MIN && 
        (millis() - _status.state_start_time) < 10000) {
        debugLog("🛑 ACCURATE: Fase critica avvio precarica");
        return false;
    }
    
    debugLog("✅ ACCURATE: Lettura accurata sicura");
    return true;
}

float SupercapCharger::getRealSupercapVoltage() {
    // *** VERSIONE MIGLIORATA CON FALLBACK INTELLIGENTE ***
    
    // Se cache diagnostico valido e recente, usalo
    if (_real_supercap_voltage > 0.1f && 
        (millis() - _last_diagnostic_reading) < _diagnostic_interval * 2) {
        debugLog("📊 CACHE: Tensione reale " + String(_real_supercap_voltage, 3) + "V (età: " + 
                String((millis() - _last_diagnostic_reading)/1000) + "s)");
        return _real_supercap_voltage;
    }
    
    // Se cache scaduto ma possiamo fare lettura accurata, falla
    if (canPerformAccurateReading()) {
        debugLog("🔄 CACHE: Scaduto, eseguo lettura accurata automatica");
        return getSupercapVoltageAccurate(75); // 75ms per aggiornamento cache
    }
    
    // Fallback: usa valore sotto carico con warning
    debugLog("⚠️ CACHE: Scaduto e lettura non sicura, uso valore sotto carico " + 
            String(_status.supercap_voltage, 3) + "V");
    return _status.supercap_voltage;
}

// === NUOVI METODI CONTROLLO CORRENTE INTELLIGENTE ===

bool SupercapCharger::performCurrentFeedbackControl() {
    if (!_config.enable_current_feedback || !_status.dcdc_enabled) {
        return false; // Controllo disabilitato o DC/DC non attivo
    }
    
    static unsigned long last_current_feedback = 0;
    unsigned long current_time = millis();
    
    // Controlla solo all'intervallo configurato
    if (current_time - last_current_feedback < _config.current_feedback_interval) {
        return true; // Troppo presto per nuovo controllo
    }
    last_current_feedback = current_time;
    
    // *** LETTURA CORRENTE VELOCE CON FILTRO AVANZATO ***
    float measured_current = ADCManager::readCurrentAmpere();
    filterCurrent(measured_current);
    float filtered_current = _status.current_filtered;
    
    // *** CALCOLA CORRENTE TARGET DINAMICA ***
    float charge_percentage = getChargePercentage();
    float target_current = calculateOptimalTargetCurrent(
        _status.supercap_voltage, 
        _status.converter_voltage, 
        charge_percentage
    );
    
    // *** CONTROLLO ERRORE CORRENTE ***
    float current_error = target_current - filtered_current;
    float error_percentage = (fabs(current_error) / target_current) * 100.0f;
    
    debugLog("🎯 FEEDBACK CORRENTE:");
    debugLog("   Target: " + String(target_current, 2) + "A");
    debugLog("   Misurata: " + String(measured_current, 2) + "A");  
    debugLog("   Filtrata: " + String(filtered_current, 2) + "A");
    debugLog("   Errore: " + String(current_error, 2) + "A (" + String(error_percentage, 1) + "%)");
    
    // *** SOGLIA TOLLERANZA ***
    if (fabs(current_error) <= _config.current_target_tolerance) {
        debugLog("✅ CORRENTE OK: Entro tolleranza ±" + String(_config.current_target_tolerance, 1) + "A");
        return true; // Corrente già nel target
    }
    
    // *** CONTROLLO OVERSHOOT CRITICO ***
    if (filtered_current > (target_current * _config.current_overshoot_limit)) {
        debugLog("🚨 OVERSHOOT CRITICO: " + String(filtered_current, 2) + "A > " + String(target_current * _config.current_overshoot_limit, 2) + "A");
        return handleSoftOvercurrent();
    }
    
    // *** REGOLAZIONE TENSIONE DC/DC PER CORREGGERE CORRENTE ***
    float new_dcdc_voltage = adaptDCDCVoltageForTargetCurrent(target_current, _status.converter_voltage);
    
    if (new_dcdc_voltage != _status.converter_voltage) {
        debugLog("🔧 REGOLAZIONE TENSIONE: " + String(_status.converter_voltage, 3) + "V → " + String(new_dcdc_voltage, 3) + "V");
        return updateDCDCVoltageGradually(new_dcdc_voltage);
    }
    
    return true;
}

float SupercapCharger::calculateOptimalTargetCurrent(float supercap_voltage, float dcdc_voltage, float charge_percentage) {
    // *** STRATEGIA CORRENTE ADATTIVA BASATA SU FASE DI CARICA ***
    
    float base_current = calculateProgressiveCurrent(supercap_voltage, dcdc_voltage);
    
    // *** MODULAZIONE BASATA SU PERCENTUALE DI CARICA ***
    float charge_factor = 1.0f;
    
    if (charge_percentage < 20.0f) {
        // Fase iniziale: corrente ridotta per stabilità
        charge_factor = 0.6f;
        debugLog("📊 FASE INIZIALE (<20%): Fattore corrente 0.6x");
    } else if (charge_percentage < 50.0f) {
        // Fase intermedia: corrente normale
        charge_factor = 0.8f;
        debugLog("📊 FASE INTERMEDIA (20-50%): Fattore corrente 0.8x");
    } else if (charge_percentage < 80.0f) {
        // Fase avanzata: corrente massima
        charge_factor = 1.0f;
        debugLog("📊 FASE AVANZATA (50-80%): Fattore corrente 1.0x");
    } else if (charge_percentage < 95.0f) {
        // Fase finale: corrente ridotta per precisione
        charge_factor = 0.7f;
        debugLog("📊 FASE FINALE (80-95%): Fattore corrente 0.7x");
    } else {
        // Fase di completamento: corrente minima
        charge_factor = 0.4f;
        debugLog("📊 FASE COMPLETAMENTO (>95%): Fattore corrente 0.4x");
    }
    
    // *** MODULAZIONE BASATA SU TEMPERATURA ***
    float temp_factor = 1.0f;
    if (_status.temperature > 50.0f) {
        temp_factor = 0.8f; // Riduzione per temperatura alta
        debugLog("🌡️ TEMP ALTA (" + String(_status.temperature, 1) + "°C): Fattore 0.8x");
    } else if (_status.temperature > 60.0f) {
        temp_factor = 0.6f; // Riduzione maggiore
        debugLog("🌡️ TEMP CRITICA (" + String(_status.temperature, 1) + "°C): Fattore 0.6x");
    }
    
    float optimal_current = base_current * charge_factor * temp_factor;
    
    // *** LIMITI ASSOLUTI ***
    optimal_current = max(optimal_current, 1.0f); // Minimo 1A
    optimal_current = min(optimal_current, _config.max_charge_current); // Massimo configurato
    
    debugLog("🎯 CORRENTE TARGET OTTIMALE:");
    debugLog("   Base: " + String(base_current, 2) + "A");
    debugLog("   Carica: " + String(charge_factor, 2) + "x");
    debugLog("   Temp: " + String(temp_factor, 2) + "x"); 
    debugLog("   Finale: " + String(optimal_current, 2) + "A");
    
    return optimal_current;
}

float SupercapCharger::adaptDCDCVoltageForTargetCurrent(float target_current, float current_voltage_dcdc) {
    // *** CONTROLLO PID SEMPLIFICATO PER TENSIONE DC/DC ***
    
    float measured_current = _status.current_filtered;
    float current_error = target_current - measured_current;
    
    // *** GUADAGNI PID OTTIMIZZATI PER SISTEMI DI POTENZA ***
    const float Kp = 0.2f;  // Proporzionale - ridotto per stabilità
    const float Ki = 0.05f; // Integrale - basso per evitare windup
    const float Kd = 0.1f;  // Derivativo - per stabilità
    
    // *** CALCOLO COMPONENTI PID ***
    static float integral_error = 0.0f;
    static float last_error = 0.0f;
    
    float proportional = Kp * current_error;
    integral_error += current_error * (_config.current_feedback_interval / 1000.0f);
    integral_error = constrain(integral_error, -5.0f, 5.0f); // Anti-windup
    float integral = Ki * integral_error;
    float derivative = Kd * (current_error - last_error) / (_config.current_feedback_interval / 1000.0f);
    
    float voltage_adjustment = proportional + integral + derivative;
    last_error = current_error;
    
    // *** LIMITAZIONE INCREMENTI ***
    voltage_adjustment = constrain(voltage_adjustment, -0.5f, 0.5f); // Max ±500mV
    
    float new_voltage = current_voltage_dcdc + voltage_adjustment;
    
    // *** LIMITI SICUREZZA ***
    new_voltage = max(new_voltage, _config.dcdc_min_voltage);
    new_voltage = min(new_voltage, _config.target_voltage);
    new_voltage = max(new_voltage, _status.supercap_voltage + 0.1f); // Min 100mV sopra supercap
    
    debugLog("🎛️ CONTROLLO PID TENSIONE:");
    debugLog("   Errore: " + String(current_error, 3) + "A");
    debugLog("   P: " + String(proportional, 3) + "V");
    debugLog("   I: " + String(integral, 3) + "V");
    debugLog("   D: " + String(derivative, 3) + "V");
    debugLog("   Regolazione: " + String(voltage_adjustment, 3) + "V");
    debugLog("   Nuova tensione: " + String(new_voltage, 3) + "V");
    
    return new_voltage;
}

bool SupercapCharger::handleSoftOvercurrent() {
    debugLog("⚠️ GESTIONE SOFT OVERCURRENT");
    
    // *** RIDUZIONE GRADUALE TENSIONE DC/DC ***
    float reduction = _status.converter_voltage * 0.05f; // Riduzione 5%
    reduction = max(reduction, 0.1f); // Minimo 100mV
    
    float new_voltage = _status.converter_voltage - reduction;
    new_voltage = max(new_voltage, _status.supercap_voltage + 0.05f); // Min 50mV sopra supercap
    
    debugLog("🔧 RIDUZIONE SOFT: " + String(_status.converter_voltage, 3) + "V → " + String(new_voltage, 3) + "V");
    
    if (updateDCDCVoltageGradually(new_voltage)) {
        // *** AGGIORNAMENTO LIMITE CORRENTE TEMPORANEO ***
        float reduced_current = _status.charge_current * 0.8f; // 80% corrente attuale
        if (_mcp_manager) {
            _mcp_manager->setOverCurrentProtection(reduced_current);
            debugLog("🛡️ LIMITE CORRENTE RIDOTTO: " + String(reduced_current, 2) + "A");
        }
        return true;
    }
    
    return false;
}

bool SupercapCharger::optimizeChargeEfficiency() {
    if (!_charging_active || _status.charge_current < 0.1f) {
        return false; // Nessuna carica attiva
    }
    
    // *** CALCOLO EFFICIENZA ISTANTANEA ***
    float efficiency = calculateEfficiency();
    
    // *** SOGLIA EFFICIENZA MINIMA ***
    const float min_efficiency = 85.0f; // 85% minimo
    
    if (efficiency < min_efficiency) {
        debugLog("⚡ EFFICIENZA BASSA: " + String(efficiency, 1) + "% < " + String(min_efficiency, 1) + "%");
        
        // *** STRATEGIA OTTIMIZZAZIONE ***
        // 1. Riduzione corrente per migliorare efficienza
        float optimal_current = _status.charge_current * 0.9f;
        
        // 2. Calcola tensione ottimale per efficienza massima
        float gap = _status.converter_voltage - _status.supercap_voltage;
        if (gap > 2.0f) {
            // Gap troppo alto causa inefficienza
            float optimal_voltage = _status.supercap_voltage + 1.5f; // Gap ottimale 1.5V
            optimal_voltage = max(optimal_voltage, _config.dcdc_min_voltage);
            
            debugLog("🎯 OTTIMIZZAZIONE EFFICIENZA:");
            debugLog("   Gap attuale: " + String(gap, 1) + "V");
            debugLog("   Tensione ottimale: " + String(optimal_voltage, 3) + "V");
            debugLog("   Corrente ottimale: " + String(optimal_current, 2) + "A");
            
            if (_mcp_manager) {
                _mcp_manager->setOverCurrentProtection(optimal_current);
            }
            return updateDCDCVoltageGradually(optimal_voltage);
        }
    }
    
    return true;
}

// === METODI CALCOLO CAPACITÀ REALE ===

float SupercapCharger::calculateCapacitanceFromConstantCurrent(float constant_current, 
                                                             float start_voltage, 
                                                             float end_voltage, 
                                                             float charge_time,
                                                             float temperature_celsius,
                                                             bool apply_esr_correction) {
    
    debugLog("🧮 CALCOLO CAPACITÀ DA CORRENTE COSTANTE AVANZATO:");
    debugLog("   Corrente: " + String(constant_current, 3) + "A");
    debugLog("   V_inizio: " + String(start_voltage, 3) + "V");
    debugLog("   V_fine: " + String(end_voltage, 3) + "V");
    debugLog("   Tempo: " + String(charge_time, 1) + "s");
    debugLog("   Temperatura: " + String(temperature_celsius, 1) + "°C");
    debugLog("   Correzione ESR: " + String(apply_esr_correction ? "SI" : "NO"));
    
    // Validazione parametri
    if (constant_current <= 0 || charge_time <= 0 || end_voltage <= start_voltage) {
        debugLog("❌ ERRORE: Parametri non validi per calcolo capacità");
        return 0.0f;
    }
    
    // *** CORREZIONE ESR ***
    float corrected_start_voltage = start_voltage;
    float corrected_end_voltage = end_voltage;
    
    if (apply_esr_correction) {
        // Stima ESR dalla caduta di tensione iniziale (tipico 10-50mΩ per supercap)
        float estimated_esr = 0.020f; // 20mΩ valore tipico
        
        // Se abbiamo dati storici di ESR, li usiamo
        if (_status.esr_estimate > 0 && _status.esr_estimate < 0.1f) {
            estimated_esr = _status.esr_estimate;
        }
        
        // Corregge le tensioni per la caduta ESR
        corrected_start_voltage = applyESRCorrection(start_voltage, constant_current, estimated_esr);
        corrected_end_voltage = applyESRCorrection(end_voltage, constant_current, estimated_esr);
        
        debugLog("   ESR stimata: " + String(estimated_esr * 1000, 1) + "mΩ");
        debugLog("   V_inizio corr: " + String(corrected_start_voltage, 3) + "V");
        debugLog("   V_fine corr: " + String(corrected_end_voltage, 3) + "V");
    }
    
    // Q = I × t (Carica = Corrente × Tempo)
    float charge_coulombs = constant_current * charge_time;
    
    // ΔV = tensione finale - tensione iniziale (corrette)
    float voltage_change = corrected_end_voltage - corrected_start_voltage;
    
    // C = Q / ΔV
    float raw_capacitance = charge_coulombs / voltage_change;
    
    // *** CORREZIONE TEMPERATURA ***
    float temperature_corrected_capacitance = applyTemperatureCorrection(raw_capacitance, temperature_celsius);
    
    debugLog("📊 RISULTATI CALCOLO AVANZATO:");
    debugLog("   Carica: " + String(charge_coulombs, 1) + "C");
    debugLog("   ΔV corretto: " + String(voltage_change, 3) + "V");
    debugLog("   Capacità grezza: " + String(raw_capacitance, 0) + "F");
    debugLog("   Capacità corretta: " + String(temperature_corrected_capacitance, 0) + "F");
    
    // Calcola incertezza
    float uncertainty = calculateUncertainty(temperature_corrected_capacitance);
    debugLog("   Incertezza: ±" + String(uncertainty, 0) + "F");
    
    // Controllo ragionevolezza (supercap tipici 1000-10000F)
    if (temperature_corrected_capacitance < 100.0f || temperature_corrected_capacitance > 20000.0f) {
        debugLog("⚠️ WARNING: Capacità calcolata fuori range tipico (100-20000F)");
    }
    
    return temperature_corrected_capacitance;
}

float SupercapCharger::calculateCapacitanceFromEnergy(float stored_energy_joules, float voltage,
                                                    float temperature_celsius,
                                                    bool apply_esr_correction) {
    
    debugLog("⚡ CALCOLO CAPACITÀ DA ENERGIA AVANZATO:");
    debugLog("   Energia: " + String(stored_energy_joules, 2) + "J");
    debugLog("   Tensione: " + String(voltage, 3) + "V");
    debugLog("   Temperatura: " + String(temperature_celsius, 1) + "°C");
    debugLog("   Correzione ESR: " + String(apply_esr_correction ? "SI" : "NO"));
    
    // Validazione parametri
    if (stored_energy_joules <= 0 || voltage <= 0) {
        debugLog("❌ ERRORE: Parametri non validi per calcolo energia");
        return 0.0f;
    }
    
    // *** CORREZIONE ESR ***
    float corrected_voltage = voltage;
    if (apply_esr_correction && _status.current_filtered > 0) {
        float estimated_esr = 0.020f; // 20mΩ valore tipico
        if (_status.esr_estimate > 0 && _status.esr_estimate < 0.1f) {
            estimated_esr = _status.esr_estimate;
        }
        corrected_voltage = applyESRCorrection(voltage, _status.current_filtered, estimated_esr);
        debugLog("   Tensione corretta ESR: " + String(corrected_voltage, 3) + "V");
    }
    
    // E = 0.5 × C × V²  -->  C = 2E / V²
    float raw_capacitance = (2.0f * stored_energy_joules) / (corrected_voltage * corrected_voltage);
    
    // *** CORREZIONE TEMPERATURA ***
    float temperature_corrected_capacitance = applyTemperatureCorrection(raw_capacitance, temperature_celsius);
    
    debugLog("📊 RISULTATO AVANZATO:");
    debugLog("   Capacità grezza: " + String(raw_capacitance, 0) + "F");
    debugLog("   Capacità corretta: " + String(temperature_corrected_capacitance, 0) + "F");
    
    // Calcola incertezza
    float uncertainty = calculateUncertainty(temperature_corrected_capacitance);
    debugLog("   Incertezza: ±" + String(uncertainty, 0) + "F");
    
    // Controllo ragionevolezza
    if (temperature_corrected_capacitance < 100.0f || temperature_corrected_capacitance > 20000.0f) {
        debugLog("⚠️ WARNING: Capacità da energia fuori range tipico");
    }
    
    return temperature_corrected_capacitance;
}

float SupercapCharger::estimateSupercapCapacitance() {
    
    debugLog("🔍 STIMA CAPACITÀ SUPERCAP DAI DATI STORICI:");
    
    // *** AGGIORNA STIMA ESR AUTOMATICAMENTE ***
    updateESREstimate();
    
    // Usa dati dalla sessione di carica corrente se disponibili
    float current_voltage = _status.supercap_voltage;
    float current_current = _status.current_filtered;
    
    // Verifica se abbiamo dati sufficienti per una stima (condizioni rilassate)
    if (current_current < 0.2f || current_voltage < 1.0f) {
        Serial.println("❌ STIMA CAPACITÀ: Dati insufficienti (I=" + String(current_current, 2) + "A, V=" + String(current_voltage, 2) + "V)");
        return 0.0f;
    }
    
    Serial.println("✅ STIMA CAPACITÀ: Dati sufficienti - procedo con calcolo");
    
    // *** STIMA IN TEMPO REALE DURANTE LA CARICA ***
    
    // Metodo 1: Se abbiamo variazione di tensione recente
    static float previous_voltage = 0.0f;
    static unsigned long previous_time = 0;
    unsigned long current_time = millis();
    
    Serial.println("🔍 CONTROLLO dV/dt:");
    Serial.println("   previous_voltage: " + String(previous_voltage, 3) + "V");
    Serial.println("   current_voltage: " + String(current_voltage, 3) + "V");
    Serial.println("   time_elapsed: " + String((current_time - previous_time) / 1000.0f, 1) + "s");
    
    if (previous_voltage > 0 && (current_time - previous_time) > 2000) { // Almeno 2 secondi
        float voltage_change = current_voltage - previous_voltage;
        float time_change = (current_time - previous_time) / 1000.0f; // in secondi
        
        Serial.println("   voltage_change: " + String(voltage_change, 3) + "V");
        Serial.println("   time_change: " + String(time_change, 1) + "s");
        Serial.println("   soglia minima: 0.005V");
        
        if (voltage_change > 0.005f) { // Tensione effettivamente aumentata (soglia ridotta)
            // dV/dt = I/C  -->  C = I / (dV/dt)
            float dV_dt = voltage_change / time_change;
            float raw_estimated_capacitance = current_current / dV_dt;
            
            Serial.println("🧮 CALCOLO CAPACITÀ:");
            Serial.println("   dV/dt: " + String(dV_dt, 6) + "V/s");
            Serial.println("   I: " + String(current_current, 3) + "A");
            Serial.println("   C_raw = I/(dV/dt): " + String(raw_estimated_capacitance, 0) + "F");
            
            // *** APPLICA CORREZIONI AVANZATE ***
            float temperature = getTemperatureForCorrection();
            float estimated_capacitance = applyTemperatureCorrection(raw_estimated_capacitance, temperature);
            
            // Calcola e memorizza incertezza
            _status.capacitance_uncertainty = calculateUncertainty(estimated_capacitance);
            
            debugLog("📊 CALCOLO TEMPO REALE AVANZATO:");
            debugLog("   V precedente: " + String(previous_voltage, 3) + "V");
            debugLog("   V attuale: " + String(current_voltage, 3) + "V");
            debugLog("   ΔV: " + String(voltage_change, 3) + "V");
            debugLog("   Δt: " + String(time_change, 1) + "s");
            debugLog("   Temperatura: " + String(temperature, 1) + "°C");
            debugLog("   dV/dt: " + String(dV_dt, 4) + "V/s");
            debugLog("   Corrente: " + String(current_current, 2) + "A");
            debugLog("   Capacità calcolata: " + String(estimated_capacitance, 0) + "F");
            
            // *** AGGIUNGE A STORICO ***
            addCapacitanceToHistory(estimated_capacitance);
            
            // Aggiorna per prossima iterazione
            previous_voltage = current_voltage;
            previous_time = current_time;
            
            // Controllo ragionevolezza (soglie ridotte per debug)
            if (estimated_capacitance >= 50.0f && estimated_capacitance <= 15000.0f) {
                debugLog("✅ STIMA VALIDA: " + String(estimated_capacitance, 0) + "F");
                debugLog("🔬 ANALISI RISULTATO:");
                debugLog("   - Valore molto basso rispetto a EEPROM (" + String(_config.capacitance, 0) + "F)");
                debugLog("   - Possibili cause: sensore corrente non calibrato o supercap degradati");
                debugLog("   - Per ora uso il valore calcolato per test");
                return estimated_capacitance;
            } else {
                debugLog("⚠️ Stima fuori range (" + String(estimated_capacitance, 0) + "F), usando valore configurato");
            }
        }
    }
    
    // Prima iterazione o dati non validi - salva per prossima volta
    if (previous_voltage == 0) {
        previous_voltage = current_voltage;
        previous_time = current_time;
        debugLog("📝 PRIMO CAMPIONE: V=" + String(current_voltage, 3) + "V - aspetto variazione");
    }
    
    // *** STIMA BASATA SU STATO DI CARICA (APPROSSIMATIVA) ***
    
    // Se siamo in carica DC progressiva, usa formula empirica
    if (_status.state == CHARGER_CHARGING_DC_PROGRESSIVE && _config.target_voltage > 0) {
        float charge_percentage = (current_voltage / _config.target_voltage) * 100.0f;
        
        // Stima empirica basata su carica percentuale e corrente
        // Usa il valore configurato dall'utente in EEPROM invece di hardcoded
        float estimated_capacitance = _config.capacitance; // Valore da EEPROM configurato dall'utente
        
        debugLog("📊 STIMA EMPIRICA:");
        debugLog("   Carica: " + String(charge_percentage, 1) + "%");
        debugLog("   Target: " + String(_config.target_voltage, 1) + "V");
        debugLog("   Capacità stimata: " + String(estimated_capacitance, 0) + "F (da config)");
        
        return estimated_capacitance;
    }
    
    debugLog("❓ Nessun metodo applicabile - usando valore configurato");
    return _config.capacitance; // Valore da EEPROM configurato dall'utente
}

bool SupercapCharger::verifyConfiguredCapacitance(float configured_capacitance, float tolerance_percentage) {
    
    debugLog("🔬 VERIFICA CAPACITÀ CONFIGURATA:");
    debugLog("   Configurata: " + String(configured_capacitance, 0) + "F");
    debugLog("   Tolleranza: ±" + String(tolerance_percentage, 1) + "%");
    
    // Calcola la capacità reale usando metodi disponibili
    float measured_capacitance = estimateSupercapCapacitance();
    
    if (measured_capacitance <= 0) {
        debugLog("❌ Impossibile misurare capacità per verifica");
        return false;
    }
    
    // Calcola la differenza percentuale
    float difference = abs(measured_capacitance - configured_capacitance);
    float percentage_difference = (difference / configured_capacitance) * 100.0f;
    
    bool within_tolerance = percentage_difference <= tolerance_percentage;
    
    debugLog("📊 RISULTATO VERIFICA:");
    debugLog("   Misurata: " + String(measured_capacitance, 0) + "F");
    debugLog("   Differenza: " + String(difference, 0) + "F (" + String(percentage_difference, 1) + "%)");
    debugLog("   Verifica: " + String(within_tolerance ? "✅ PASSATA" : "❌ FALLITA"));
    
    if (!within_tolerance) {
        debugLog("⚠️ AVVISO: Capacità misurata differisce significativamente da quella configurata");
        debugLog("   Considerare aggiornamento configurazione o verifica hardware");
    }
    
    return within_tolerance;
}