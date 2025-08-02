/**
 * @file supercap_charger.h
 * @brief Sistema di Ricarica Intelligente Rapida per Supercondensatori - Progetto SonicBoom
 * @author Marcello Mangione
 * @date 2024
 * 
 * Sistema ottimizzato per la carica rapida di supercondensatori 3200-5000F con:
 * - Pre-carica minima fino a 2V (60-90 minuti invece di 11 ore)
 * - Carica DC/DC con tensione progressiva (2V-15V in 1-2 ore)
 * - Controllo multi-sorgente (batteria, convertitore DC/DC, pannello solare)
 * - Protezioni avanzate e monitoraggio continuo
 * - Tempo totale ottimizzato: 3 ore invece di 11+ ore
 */

#ifndef SUPERCAP_CHARGER_H
#define SUPERCAP_CHARGER_H

#include <Arduino.h>
#include "../core/config.h"
#include "mcp4161_manager.h"
#include "gpio_manager.h"
#include "temp_sensor.h"
#include "lcd_display.h"

/**
 * @brief Stati operativi del sistema di ricarica intelligente
 * @details Macchina a stati finiti che gestisce il ciclo completo di ricarica:
 * 
 * @section state_flow Flusso degli Stati
 * ```
 * STANDBY → PRE_CHARGING_MIN → CHARGING_DC_PROGRESSIVE → MAINTAINING
 *    ↓           ↓                      ↓                     ↓
 * SOLAR ←――――――――――――――――――――――――――――――――――――――――――――――――――――→ ERROR
 *    ↓                                                         ↓
 * PROTECTION_ACTIVE ←―――――――――――――――――――――――――――――――――――――――――――――――
 * ```
 * 
 * @note La transizione tra stati dipende dalla tensione attuale dei supercondensatori
 *       e dalle condizioni di sicurezza del sistema
 */
enum ChargerState {
    CHARGER_STANDBY,                 ///< Sistema in standby, monitoraggio ogni 5 secondi
    CHARGER_IDLE,                    ///< Sistema inattivo dopo reset watchdog  
    CHARGER_PRE_CHARGING_MIN,        ///< Pre-carica minima da batteria (0V-2V, 60-90 min)
    CHARGER_CHARGING_DC_PROGRESSIVE, ///< Carica DC/DC con tensione progressiva (2V-15V)
    CHARGER_CHARGING_SOLAR,          ///< Carica da pannello solare (priorità quando disponibile)
    CHARGER_MAINTAINING,             ///< Mantenimento tensione target (>12V)
    CHARGER_ERROR,                   ///< Stato di errore con protezioni attive
    CHARGER_PROTECTION_ACTIVE,       ///< Protezioni temporanee attive (recovery automatico)
    CHARGER_SYSTEM_DISABLED          ///< Sistema disabilitato - solo solare mantiene supercap
};

/**
 * @brief Tipi di fonte di alimentazione per la ricarica
 * @details Il sistema gestisce automaticamente la selezione della fonte ottimale
 *          basandosi sulla tensione dei supercondensatori e sulla disponibilità
 * 
 * @section source_priority Priorità delle Fonti
 * 1. **SOURCE_SOLAR**: Priorità massima quando disponibile (eco-friendly)
 * 2. **SOURCE_DC_CONV**: Carica rapida controllata (2V-15V)
 * 3. **SOURCE_BATTERY**: Pre-carica lenta ma sicura (0V-2V)
 * 4. **SOURCE_NONE**: Nessuna fonte attiva (monitoraggio)
 */
enum PowerSource {
    SOURCE_NONE,      ///< Nessuna fonte attiva - solo monitoraggio
    SOURCE_BATTERY,   ///< Carica diretta da batteria 12V (pre-carica minima 0-2V)
    SOURCE_DC_CONV,   ///< Convertitore DC/DC con controllo tensione progressivo (2-15V)
    SOURCE_SOLAR      ///< Pannello solare 3-30V→12V/2A (priorità eco-friendly)
};

/**
 * @brief Tipi di errore del sistema
 */
enum ChargerError {
    ERROR_NONE,                    // Nessun errore
    ERROR_OVERCURRENT,             // Sovracorrente rilevata
    ERROR_OVERVOLTAGE_SUPERCAP,    // Sovratensione supercondensatori
    ERROR_OVERTEMPERATURE,         // Sovratemperatura
    ERROR_UNDERVOLTAGE_BATTERY,    // Sottotensione batteria
    ERROR_ADC_FAILURE,             // Errore lettura ADC
    ERROR_MCP4161_FAILURE,         // Errore comunicazione potentiometri
    ERROR_HARDWARE_FAILURE         // Errore hardware generico
};

/**
 * @brief Struttura per memorizzare i parametri operativi attuali
 */
struct ChargerStatus {
    // Tensioni principali
    float supercap_voltage;      // Tensione supercondensatori (V)
    float battery_voltage;       // Tensione batteria servizi (V)
    float solar_voltage;         // Tensione pannello solare (V)
    float converter_voltage;     // Tensione impostata convertitore DC/DC (V)
    
    // Correnti
    float charge_current;        // Corrente di carica attuale (A)
    float current_filtered;      // Corrente filtrata (media mobile) (A)
    
    // Temperature
    float temperature;           // Temperatura sistema (°C)
    
    // === NUOVI PARAMETRI PER CORREZIONI AVANZATE ===
    float esr_estimate;          // Stima resistenza interna ESR (Ω)
    float capacitance_uncertainty; // Incertezza ultima misura capacità (±F)
    
    // === MEDIA STORICA CAPACITÀ ===
    float capacitance_history[10]; // Ultimi 10 valori misurati
    int history_count;            // Numero di valori validi in history
    int history_index;            // Indice circolare per inserimento
    float capacitance_average;    // Media storica
    
    // Stati operativi
    ChargerState state;          // Stato attuale del caricabatteria
    PowerSource active_source;   // Fonte di alimentazione attiva
    ChargerError error;          // Ultimo errore rilevato
    
    // Controlli attivi
    bool battery_enabled;        // Carica da batteria abilitata
    bool dcdc_enabled;          // Convertitore DC/DC abilitato
    bool solar_enabled;         // Carica solare abilitata
    
    // *** FLAG ISTERESI VMIN/VMAX ***
    bool vmax_reached_flag;     // true = VMax raggiunto, BLOCCA ricarica fino a VMin
    bool charging_allowed;      // true = può caricare (VMin raggiunto dopo VMax)
    
    // Timing e contatori
    unsigned long state_start_time;     // Timestamp inizio stato attuale
    unsigned long last_voltage_update;  // Ultimo aggiornamento tensione
    unsigned long protection_start_time; // Timestamp attivazione protezione
    uint16_t charge_cycles;             // Numero di cicli di carica completati
    
    // Efficienza e prestazioni
    float efficiency;            // Efficienza energetica calcolata (%)
    float energy_transferred;    // Energia trasferita in questa sessione (Wh)
    uint32_t time_to_target;     // Tempo stimato per raggiungere target (secondi)

    // Nuovi campi per la stima della capacità
    float last_estimated_capacity_F;         // Memorizza l'ultima capacità calcolata in Farad
    bool capacitance_estimated_this_cycle;   // Flag per eseguire il calcolo una sola volta per ciclo
};

/**
 * @brief Parametri di configurazione del sistema di ricarica
 */
struct ChargerConfig {
    // CONFIGURAZIONE DINAMICA: Valori caricati da EEPROM (configurabili via web)
    float target_voltage = 14.5f;        // Tensione OFF (Vmax da EEPROM)
    float activation_voltage = 13.5f;    // Tensione ON (Vmin da EEPROM)
    float protection_voltage = 15.0f;    // Tensione di protezione supercap (V) - LIMITE ASSOLUTO HARDWARE
    float precharge_voltage = 1.6f;      // Tensione minima per pre-carica (V) - Velocità ottimale
    float max_supercap_voltage = 15.0f;  // Tensione massima supercondensatori (V) - LIMITE ASSOLUTO HARDWARE
    float min_battery_voltage = 8.5f;    // Tensione minima batteria per operazione (V) - Ridotta per diodo protezione (~11.6V reali → ~12.2V pre-diodo)
    float min_solar_voltage = 3.0f;      // Tensione minima convertitore solare (3-30V → 12V fissi, 2A max)
    
    // Correnti limite
    float max_charge_current = 15.0f;    // Corrente massima di carica (A) - Limitata per evitare surriscaldamento
    float protection_current = 13.0f;    // Soglia protezione sovracorrente (A) - Ridotta per maggiore sicurezza
    float emergency_current = 25.0f;     // Soglia emergenza (A)
    float precharge_current = 0.5f;      // Corrente pre-carica da batteria (A)
    
    // Parametri supercondensatori
    float capacitance = 3300.0f;         // Capacità supercondensatori (F)
    
    // Temperature limite
    float max_temperature = 80.0f;       // Temperatura massima operativa (°C) - Ottimizzata per IC7
    float warning_temperature = 70.0f;   // Temperatura di warning (°C) - Early warning
    float emergency_temperature = 90.0f; // Temperatura di emergenza (°C) - Prima del thermal shutdown
    
    // Parametri controllo tensione progressivo
    float dcdc_min_voltage = 8.0f;       // Tensione minima convertitore (V)
    float dcdc_max_voltage = 24.0f;      // Tensione massima convertitore (V)
    float dcdc_start_voltage = 8.0f;     // Tensione di partenza DC/DC (V) - specifiche cliente
    float voltage_increment = 0.2f;       // Incremento tensione (V) - Step fisso 0.2V per rampa sempre lineare
    uint32_t voltage_update_interval = 1000; // Intervallo aggiornamento tensione (ms) - Ridotto per controllo più reattivo
    
    // *** PARAMETRI MANTENIMENTO VELOCE ***
    float maintenance_voltage_step = 0.1f;    // Step tensione mantenimento (V) - VELOCE con trucco nautico
    float maintenance_fine_step = 0.1f;       // Step aggiustamento fine (V) - CONSISTENTE
    uint32_t maintenance_check_interval = 2000; // Controlli mantenimento (ms) - FREQUENTI
    float maintenance_safety_margin = 0.1f;   // Margine sicurezza da target (V) - CONSERVATIVO
    float maintenance_current_limit = 3.0f;   // Limite corrente mantenimento (A) - RIDOTTO
    
    // Timing operativo
    uint32_t adc_fast_interval = 100;    // Letture ADC corrente (ms)
    uint32_t adc_normal_interval = 500;  // Letture ADC normali (ms)
    uint32_t protection_check_interval = 1000; // Controlli protezione (ms)
    uint32_t display_update_interval = 2000;   // Aggiornamento display (ms)
    uint32_t standby_check_interval = 5000;    // Controlli in standby (ms)
    
    // *** NUOVI PARAMETRI CONTROLLO CORRENTE INTELLIGENTE ***
    uint32_t current_feedback_interval = 200;     // Feedback corrente veloce (ms)
    float current_target_tolerance = 0.5f;        // Tolleranza target corrente (A) 
    float current_ramp_step = 0.1f;               // Step rampa corrente (A/ciclo)
    float current_overshoot_limit = 1.5f;         // Limite overshoot corrente (x target)
    bool enable_current_feedback = true;          // Abilita controllo feedback corrente
    
    // Tolleranze e soglie
    float voltage_tolerance = 0.1f;      // Tolleranza tensione target (V)
    float current_filter_alpha = 0.1f;   // Fattore filtro media mobile corrente
    uint8_t max_calibration_attempts = 5; // Tentativi massimi calibrazione
    uint32_t protection_timeout = 30000;  // Timeout protezioni temporanee (ms)
};

/**
 * @brief Classe principale per il Sistema di Ricarica Intelligente
 */
class SupercapCharger {
public:
    /**
     * @brief Costruttore del sistema di ricarica
     */
    SupercapCharger();
    
    /**
     * @brief Distruttore del sistema di ricarica
     */
    ~SupercapCharger();
    
    /**
     * @brief Inizializza il sistema di ricarica
     * @param mcp_manager Puntatore al manager MCP4161
     * @param config Configurazione personalizzata (opzionale)
     * @return true se inizializzazione riuscita
     */
    bool begin(MCP4161Manager* mcp_manager, const ChargerConfig* config = nullptr);
    
    /**
     * @brief Ciclo principale del sistema di ricarica
     * Da chiamare continuamente nel loop() principale
     */
    void update();
    
    /**
     * @brief Avvia il processo di ricarica automatica
     * @return true se avvio riuscito
     */
    bool startCharging();
    
    /**
     * @brief Ferma il processo di ricarica
     * @param emergency Se true, arresto di emergenza immediato
     * @return true se arresto riuscito
     */
    bool stopCharging(bool emergency = false);
    
    /**
     * @brief Imposta una nuova tensione target
     * @param voltage Nuova tensione target (V)
     * @return true se impostazione riuscita
     */
    bool setTargetVoltage(float voltage);
    
    /**
     * @brief Forza l'uso di una specifica fonte di alimentazione
     * @param source Fonte da utilizzare
     * @return true se cambio riuscito
     */
    bool forceSource(PowerSource source);
    
    /**
     * @brief Abilita/disabilita la selezione automatica della fonte
     * @param enabled true per abilitare selezione automatica
     */
    void setAutoSourceSelection(bool enabled);
    
    /**
     * @brief Ottiene lo stato attuale del sistema
     * @return Struttura ChargerStatus con tutti i parametri
     */
    const ChargerStatus& getStatus() const;
    
    /**
     * @brief Ottiene la configurazione attuale
     * @return Struttura ChargerConfig
     */
    const ChargerConfig& getConfig() const;
    
    /**
     * @brief Aggiorna la configurazione del sistema
     * @param config Nuova configurazione
     * @return true se aggiornamento riuscito
     */
    bool updateConfig(const ChargerConfig& config);
    
    /**
     * @brief Resetta tutti gli errori e tenta un recovery
     * @return true se reset riuscito
     */
    bool resetErrors();
    
    /**
     * @brief Ottiene una descrizione testuale dello stato attuale
     * @return String con descrizione stato
     */
    String getStateDescription() const;
    
    /**
     * @brief Ottiene una descrizione testuale per uno stato specifico
     * @param state Stato da descrivere
     * @return String con descrizione stato
     */
    String getStateDescriptionForState(ChargerState state) const;
    
    /**
     * @brief Ottiene una descrizione testuale dell'errore attuale
     * @return String con descrizione errore
     */
    String getErrorDescription() const;
    
    /**
     * @brief Calcola il tempo stimato per completare la ricarica
     * @return Tempo in secondi (0 se non disponibile)
     */
    uint32_t getEstimatedTimeToComplete() const;
    
    /**
     * @brief Ottiene la percentuale di carica attuale
     * @return Percentuale (0-100%)
     */
    float getChargePercentage() const;
    
    /**
     * @brief Ottiene la corrente di carica attuale dal sistema
     * @return Corrente in Ampere (0 se nessuna fonte attiva)
     */
    float getChargeCurrent() const;
    
    /**
     * @brief Esegue test di autodiagnostica del sistema
     * @return true se tutti i test sono passati
     */
    bool performSelfTest();
    
    // RIMOSSO: setClientConfiguration e getClientConfiguration
    // Ora si usano solo valori dinamici da EEPROM configurabili via web

    /**
     * @brief Aggiorna i parametri supercap da interfaccia web
     * @param min_voltage Tensione minima di riattivazione (V)
     * @param max_voltage Tensione massima di carica (V)
     * @param max_current Corrente massima di carica (A)
     * @param capacitance Capacità totale supercap (F)
     * @return true se aggiornamento riuscito
     */
    bool updateSupercapParameters(float min_voltage, float max_voltage, float max_current, float capacitance);

    /**
     * @brief Carica i parametri supercap dalla memoria EEPROM
     * @return true se caricamento riuscito
     */
    bool loadSupercapParametersFromStorage();

    // *** METODI PUBBLICI CONTROLLO ABILITAZIONE SISTEMA ***
    void enableSystemControl(bool enable = true);
    void setBatteryEnableThresholds(float enable_threshold, float disable_threshold);
    bool isSystemControlEnabled() const { return _system_control_enabled; }
    bool isSystemEnabled() const { return _system_enabled; }
    String getSystemEnableStatus() const;
    
    // Diagnostica controllo abilitazione
    float getBatteryEnableVoltage() const;
    bool validateSystemEnableHardware();
    bool checkSystemEnableCondition();
    
    // Gestione stato sistema disabilitato
    void handleSystemDisabledState();
    
    // === METODI DIAGNOSTICI ===
    bool isDiagnosticNeeded();
    bool performDiagnosticReading();
    float getRealSupercapVoltage();
    void forceDiagnosticReading();

    // === METODI LETTURA INTELLIGENTE TENSIONE SUPERCAP ===
    enum DecisionType {
        FINE_TUNING,        ///< Regolazione fine DC/DC - veloce
        CRITICAL_DECISION,  ///< Decisioni critiche - accurata
        DISPLAY_UPDATE,     ///< Aggiornamento display - dal cache
        PROTECTION_CHECK    ///< Controlli protezione - molto accurata
    };
    
    /**
     * @brief Lettura tensione supercap ottimizzata per tipo di decisione
     * @param decision_type Tipo di decisione che richiede il valore
     * @return Tensione supercap appropriata per il contesto
     */
    float getSupercapVoltageForDecision(DecisionType decision_type);
    
    /**
     * @brief Lettura veloce sotto carico per feedback continuo
     * @return Tensione supercap sotto carico (veloce ma meno precisa)
     */
    float getSupercapVoltageFast();
    
    /**
     * @brief Lettura accurata con disconnessione minima
     * @param disconnect_time_ms Tempo disconnessione in ms (default 50ms)
     * @return Tensione supercap reale senza carico
     */
    float getSupercapVoltageAccurate(unsigned long disconnect_time_ms = 50);
    
    /**
     * @brief Verifica se è sicuro fare una lettura accurata ora
     * @return true se può disconnettere brevemente le fonti
     */
    bool canPerformAccurateReading();

    /**
     * @brief Calcola la corrente progressiva per proteggere il diodo
     * @param supercap_voltage Tensione supercap
     * @param dcdc_voltage Tensione DC/DC
     * @return Corrente sicura per il gap attuale
     */
    float calculateProgressiveCurrent(float supercap_voltage, float dcdc_voltage);

    // *** NUOVI METODI CONTROLLO CORRENTE INTELLIGENTE ***
    
    /**
     * @brief Controlla il feedback di corrente e regola dinamicamente
     * @return true se controllo riuscito
     */
    bool performCurrentFeedbackControl();
    
    /**
     * @brief Calcola la corrente target ottimale basata su condizioni attuali
     * @param supercap_voltage Tensione attuale supercap
     * @param dcdc_voltage Tensione attuale DC/DC  
     * @param charge_percentage Percentuale di carica (0-100%)
     * @return Corrente target ottimale
     */
    float calculateOptimalTargetCurrent(float supercap_voltage, float dcdc_voltage, float charge_percentage);
    
    /**
     * @brief Adatta la tensione DC/DC per raggiungere una corrente target
     * @param target_current Corrente obiettivo (A)
     * @param current_voltage_dcdc Tensione DC/DC attuale (V)
     * @return Nuova tensione DC/DC ottimizzata
     */
    float adaptDCDCVoltageForTargetCurrent(float target_current, float current_voltage_dcdc);
    
    /**
     * @brief Rileva e gestisce condizioni di sovracorrente soft
     * @return true se gestione riuscita, false se protezione necessaria
     */
    bool handleSoftOvercurrent();
    
    /**
     * @brief Ottimizza la carica in base all'efficienza energetica
     * @return true se ottimizzazione applicata
     */
    bool optimizeChargeEfficiency();

    // *** METODI CALCOLO CAPACITÀ REALE ***
    
    /**
     * @brief Calcola la capacità reale del supercap usando carica a corrente costante con correzioni avanzate
     * @details Formula: C = Q/ΔV = (I × t) / (V_finale - V_iniziale) con correzioni temperatura e ESR
     * @param constant_current Corrente costante durante la misura (A)
     * @param start_voltage Tensione iniziale (V)
     * @param end_voltage Tensione finale (V)
     * @param charge_time Tempo di carica in secondi
     * @param temperature_celsius Temperatura ambiente per correzione (°C, default 25°C)
     * @param apply_esr_correction Applica correzione ESR (default true)
     * @return Capacità calcolata in Farad con correzioni
     */
    float calculateCapacitanceFromConstantCurrent(float constant_current, 
                                                 float start_voltage, 
                                                 float end_voltage, 
                                                 float charge_time,
                                                 float temperature_celsius = 25.0f,
                                                 bool apply_esr_correction = true);
    
    /**
     * @brief Calcola la capacità usando l'energia accumulata con correzioni avanzate
     * @details Formula: C = 2E / V² dove E = 0.5 × C × V² con correzioni temperatura e ESR
     * @param stored_energy_joules Energia misurata in Joule
     * @param voltage Tensione a cui è misurata l'energia (V)
     * @param temperature_celsius Temperatura ambiente per correzione (°C, default 25°C)
     * @param apply_esr_correction Applica correzione ESR (default true)
     * @return Capacità calcolata in Farad con correzioni
     */
    float calculateCapacitanceFromEnergy(float stored_energy_joules, float voltage,
                                       float temperature_celsius = 25.0f,
                                       bool apply_esr_correction = true);
    
    /**
     * @brief Stima la capacità totale del banco supercap basandosi sui dati di carica
     * @details Analizza i dati storici di carica per stimare la capacità reale
     * @return Capacità stimata in Farad (0 se dati insufficienti)
     */
    float estimateSupercapCapacitance();
    
    /**
     * @brief Verifica la capacità configurata confrontandola con le misurazioni
     * @param configured_capacitance Capacità configurata (F)
     * @param tolerance_percentage Tolleranza percentuale (default 10%)
     * @return true se la capacità misurata rientra nella tolleranza
     */
    bool verifyConfiguredCapacitance(float configured_capacitance, float tolerance_percentage = 10.0f);
    
    /**
     * @brief Applica correzione temperatura alla capacità misurata
     * @details Coefficiente tipico: -0.5%/°C per supercondensatori
     * @param raw_capacitance Capacità misurata senza correzione (F)
     * @param temperature_celsius Temperatura ambiente (°C)
     * @param reference_temp Temperatura di riferimento (°C, default 25°C)
     * @return Capacità corretta per temperatura (F)
     */
    float applyTemperatureCorrection(float raw_capacitance, float temperature_celsius, float reference_temp = 25.0f);
    
    /**
     * @brief Stima la resistenza interna (ESR) del supercondensatore
     * @details Usa la caduta di tensione iniziale per stimare ESR
     * @param voltage_drop Caduta di tensione all'inizio della carica (V)
     * @param current Corrente di carica (A)
     * @return ESR stimata (Ω)
     */
    float estimateESR(float voltage_drop, float current);
    
    /**
     * @brief Applica correzione ESR al calcolo di capacità
     * @details Corregge la tensione per la caduta dovuta alla resistenza interna
     * @param raw_voltage Tensione misurata (V)
     * @param current Corrente (A)
     * @param esr_ohms ESR stimata (Ω)
     * @return Tensione corretta (V)
     */
    float applyESRCorrection(float raw_voltage, float current, float esr_ohms);
    
    /**
     * @brief Calcola l'incertezza della misura di capacità
     * @details Stima l'errore basato su precisione ADC e stabilità misure
     * @param capacitance_value Valore di capacità calcolato (F)
     * @param voltage_precision Precisione tensione (V, default 0.01V)
     * @param current_precision Precisione corrente (A, default 0.01A)
     * @param time_precision Precisione temporale (s, default 0.1s)
     * @return Incertezza stimata (±F)
     */
    float calculateUncertainty(float capacitance_value, float voltage_precision = 0.01f, 
                              float current_precision = 0.01f, float time_precision = 0.1f);

    // === GESTIONE OVERCORRENTE INTELLIGENTE ===

private:
    // === COMPONENTI HARDWARE ===
    MCP4161Manager* _mcp_manager;        ///< Manager potentiometri digitali
    TempSensor* _temp_sensor;            ///< Sensore temperatura
    LCDDisplay* _lcd_display;            ///< Display LCD
    
    // === CONFIGURAZIONE E STATO ===
    ChargerConfig _config;               ///< Configurazione attuale
    ChargerStatus _status;               ///< Stato operativo attuale
    
    // === METODI AUSILIARI CORREZIONI ===
    bool updateESREstimate();            ///< Aggiorna stima ESR automaticamente
    float getTemperatureForCorrection(); ///< Ottiene temperatura per correzioni
    
    // === METODI MEDIA STORICA ===
    void addCapacitanceToHistory(float capacitance_value); ///< Aggiunge valore allo storico
    void updateCapacitanceAverage();     ///< Ricalcola media storica
    float getHistoricalCapacitance();    ///< Ottiene capacità media storica
    void clearCapacitanceHistory();      ///< Azzera storico
    
    // === FLAGS OPERATIVI ===
    bool _initialized;                   ///< Sistema inizializzato
    bool _charging_active;               ///< Processo di ricarica attivo
    bool _auto_source_selection;        ///< Selezione automatica fonte
    bool _dcdc_initialized;              ///< Convertitore DC/DC inizializzato
    bool _dcdc_enabled;                  ///< Convertitore DC/DC abilitato
    bool _protection_active;             ///< Protezioni temporanee attive
    
    // === DIAGNOSTICA ===
    bool _diagnostics_enabled;           ///< Diagnostica abilitata
    unsigned long _last_diagnostic_time; ///< Ultimo controllo diagnostico
    unsigned long _diagnostic_interval;  ///< Intervallo controlli diagnostici
    
    // === VARIABILI DIAGNOSTICA TENSIONE REALE ===
    float _real_supercap_voltage;                ///< Tensione reale supercap misurata senza carico
    float _loaded_supercap_voltage;              ///< Tensione supercap sotto carico
    unsigned long _last_diagnostic_reading;     ///< Timestamp ultima lettura diagnostica
    unsigned long _diagnostic_disconnect_time;  ///< Tempo disconnessione per lettura (100ms)
    bool _diagnostic_in_progress;               ///< Flag lettura diagnostica in corso
    unsigned long _diagnostic_disconnect_start; ///< Inizio disconnessione diagnostica
    
    // === FLAG CONTROLLO STATO SISTEMA DISABILITATO ===
    bool _first_disabled_entry_done;            ///< Flag per riconoscere nuovo ingresso in stato disabilitato
    
    // === TIMING VARIABILI ===
    unsigned long _last_adc_read;
    unsigned long _last_protection_check;
    unsigned long _last_display_update;
    unsigned long _last_voltage_adjust;
    
    // === WATCHDOG ANTI-LOOP INFINITO ===
    unsigned long _last_state_change_time;    ///< Timestamp ultimo cambio stato
    unsigned long _last_voltage_change_time;  ///< Timestamp ultimo cambio tensione significativo
    int _consecutive_same_decisions;          ///< Contatore decisioni consecutive identiche
    float _last_decision_voltage;             ///< Ultima tensione target decisa
    unsigned long _watchdog_reset_count;      ///< Contatore reset watchdog
    
    // Costanti watchdog
    static const unsigned long WATCHDOG_STATE_TIMEOUT = 300000;     ///< 5 minuti senza cambio stato
    static const unsigned long WATCHDOG_VOLTAGE_TIMEOUT = 900000;   ///< 15 minuti senza progressi tensione (aumentato per mantenimento nautico)
    static const int MAX_CONSECUTIVE_DECISIONS = 10;                ///< Massimo decisioni identiche consecutive
    static const float MIN_VOLTAGE_CHANGE;                          ///< Minimo cambio tensione significativo (0.05V)
    
    // === METODI PRIVATI PRINCIPALI ===

    /**
     * @brief Calcola tensione DC/DC sicura basata su distanza dal target
     * @param supercap_voltage Tensione attuale supercap
     * @param distance_to_target Distanza dal target in Volt
     * @return Tensione sicura per DC/DC
     */
    float calculateSafeVoltage(float supercap_voltage, float distance_to_target);
    
    /**
     * @brief Legge tutti i valori ADC e aggiorna lo stato
     */
    void readSensors();
    
    /**
     * @brief Esegue tutti i controlli di protezione
     * @return true se tutto OK, false se protezione attivata
     */
    bool checkProtections();
    
    /**
     * @brief Determina la strategia di ricarica ottimale
     */
    void updateChargingStrategy();
    
    /**
     * @brief Gestisce la macchina a stati del caricabatteria
     */
    void handleStateMachine();
    
    /**
     * @brief Aggiorna il display con le informazioni attuali
     */
    void updateDisplay();
    
    // === GESTIONE STATI ===
    
    /**
     * @brief Gestisce lo stato STANDBY
     */
    void handleStandbyState();
    
    /**
     * @brief Gestisce lo stato PRE_CHARGING_MIN
     */
    void handlePreChargingMinState();
    
    /**
     * @brief Gestisce lo stato CHARGING_DC_PROGRESSIVE
     */
    void handleChargingDCProgressiveState();
    
    /**
     * @brief Gestisce lo stato CHARGING_SOLAR
     */
    void handleChargingSolarState();
    
    /**
     * @brief Gestisce lo stato MAINTAINING
     */
    void handleMaintainingState();
    
    /**
     * @brief Gestisce lo stato ERROR
     */
    void handleErrorState();
    
    /**
     * @brief Gestisce lo stato PROTECTION_ACTIVE
     */
    void handleProtectionActiveState();
    

    
    // === CONTROLLO FONTI DI ALIMENTAZIONE ===
    
    /**
     * @brief Abilita la carica da batteria per pre-carica minima
     * @return true se abilitazione riuscita
     */
    bool enableBatteryCharging();
    
    /**
     * @brief Disabilita la carica da batteria
     * @return true se disabilitazione riuscita
     */
    bool disableBatteryCharging();
    
    /**
     * @brief Abilita il convertitore DC/DC con tensione specificata
     * @param voltage Tensione da impostare (V)
     * @return true se abilitazione riuscita
     */
    bool enableDCDCCharging(float voltage);
    
    /**
     * @brief Disabilita il convertitore DC/DC
     * @return true se disabilitazione riuscita
     */
    bool disableDCDCCharging();
    
    /**
     * @brief Abilita la carica da pannello solare
     * @return true se abilitazione riuscita
     */
    bool enableSolarCharging();
    
    /**
     * @brief Disabilita la carica da pannello solare
     * @return true se disabilitazione riuscita
     */
    bool disableSolarCharging();
    
    /**
     * @brief Disabilita tutte le fonti di alimentazione
     */
    void disableAllSources();
    
    // === CONTROLLO TENSIONE PROGRESSIVO ===
    
    /**
     * @brief Calcola la tensione ottimale del convertitore DC/DC
     * @return Tensione da impostare (V)
     */
    float calculateOptimalDCDCVoltage();
    
    /**
     * @brief Aggiorna gradualmente la tensione del convertitore
     * @param target_voltage Tensione target (V)
     * @return true se aggiornamento riuscito
     */
    bool updateDCDCVoltageGradually(float target_voltage);
    
    /**
     * @brief Verifica se è sicuro aumentare la tensione
     * @return true se è sicuro aumentare
     */
    bool isSafeToIncreaseVoltage();
    
    // === PROTEZIONI E SICUREZZA ===
    
    /**
     * @brief Controlla la protezione da sovracorrente
     * @return true se OK, false se protezione attivata
     */
    bool checkOvercurrentProtection();
    
    /**
     * @brief Controlla la protezione da sovratensione
     * @return true se OK, false se protezione attivata
     */
    bool checkOvervoltageProtection();
    
    /**
     * @brief Verifica protezioni temperatura con controllo intelligente
     * @return true se sistema sicuro, false se protezione attivata
     */
    bool checkOvertemperatureProtection();
    
    /**
     * @brief Controlla la protezione da sottotensione batteria
     * @return true se OK, false se protezione attivata
     */
    bool checkUndervoltageProtection();
    
    /**
     * @brief Attiva una protezione specifica
     * @param error Tipo di errore rilevato
     */
    void activateProtection(ChargerError error);
    
    /**
     * @brief Tenta il recovery automatico dalle protezioni
     * @return true se recovery riuscito
     */
    bool attemptProtectionRecovery();
    
    // === UTILITÀ E CALCOLI ===
    
    /**
     * @brief Calcola l'efficienza energetica attuale
     * @return Efficienza in percentuale (0-100%)
     */
    float calculateEfficiency();
    
    /**
     * @brief Filtra la corrente con media mobile
     * @param new_current Nuovo valore di corrente (A)
     */
    void filterCurrent(float new_current);
    
    /**
     * @brief Determina se il pannello solare è disponibile
     * @return true se pannello solare utilizzabile
     */
    bool isSolarAvailable();
    
    /**
     * @brief Determina la fonte di alimentazione ottimale
     * @return Fonte consigliata
     */
    PowerSource selectOptimalSource();
    
    /**
     * @brief Cambia stato del sistema
     * @param new_state Nuovo stato
     */
    void changeState(ChargerState new_state);
    
    /**
     * @brief Verifica se una transizione di stato è valida
     * @param from_state Stato di partenza
     * @param to_state Stato di destinazione
     * @return true se transizione valida
     */
    bool isValidStateTransition(ChargerState from_state, ChargerState to_state);
    
    /**
     * @brief Stampa messaggio di debug se abilitato
     * @param message Messaggio da stampare
     */
    void debugLog(const String& message);

    // *** WATCHDOG ANTI-LOOP INFINITO ***
    /**
     * @brief Controlla il watchdog anti-loop e resetta se necessario
     * @return true se tutto OK, false se è stato necessario un reset
     */
    bool checkChargerWatchdog();
    
    /**
     * @brief Reset sicuro del charger in caso di loop infinito
     */
    void resetChargerSafely();
    
    /**
     * @brief Aggiorna i contatori del watchdog
     * @param current_voltage Tensione attuale supercap
     * @param target_voltage Tensione target MCP
     */
    void updateWatchdogCounters(float current_voltage, float target_voltage);

    // *** CONTROLLO ABILITAZIONE SISTEMA ***
    bool _system_control_enabled = true;         // Controllo abilitazione attivo di default
    bool _system_enabled = true;                 // Sistema attualmente abilitato
    float _battery_enable_threshold = 5.0f;      // Soglia abilitazione sistema (5V) - CHIAVE ON da 5V
    float _battery_disable_threshold = 3.0f;     // Soglia disabilitazione sistema (3V) - CHIAVE OFF sotto 3V
    unsigned long _system_state_change_time = 0; // Momento ultimo cambio stato
    
    // Metodi privati controllo abilitazione
    bool isBatteryEnableSignalValid(float battery_voltage);
    
    /**
     * @brief Controllo di sicurezza globale - BLOCCA TUTTO SE CHIAVE OFF
     * @return false se chiave OFF (blocca operazione), true se chiave ON (continua)
     */
    bool isSystemSafeToOperate();
    
};

// === VARIABILE GLOBALE DEBUG ===
extern bool SUPERCAP_VERBOSE_DEBUG; // Controllo debug dettagliato - impostare false per disabilitare

// === COSTANTI GLOBALI ===

// Valori di resistenza per pre-carica batteria (documento: R1 + R2 = 24Ω)
constexpr float PRECHARGE_RESISTANCE_TOTAL = 24.0f;  // Ω
constexpr float PRECHARGE_CURRENT_LIMIT = 0.5f;      // A (12V/24Ω)
constexpr uint16_t PRECHARGE_POWER_RATING = 40;      // W (2x 20W resistenze)

// Timing ottimizzato per carica rapida
constexpr uint32_t PRECHARGE_ESTIMATED_TIME = 5400;  // secondi (90 minuti)
constexpr uint32_t DCDC_CHARGE_ESTIMATED_TIME = 5400; // secondi (90 minuti)
constexpr uint32_t TOTAL_CHARGE_ESTIMATED_TIME = 10800; // secondi (3 ore totali)

// Margini di sicurezza
constexpr float VOLTAGE_SAFETY_MARGIN = 0.5f;        // V
constexpr float CURRENT_SAFETY_MARGIN = 2.0f;        // A
constexpr float TEMPERATURE_SAFETY_MARGIN = 10.0f;   // °C

#endif // SUPERCAP_CHARGER_H