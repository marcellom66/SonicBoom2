/**
 * @file charger_display_ui.h
 * @brief Interfaccia utente e gestione display per Sistema di Ricarica Supercondensatori
 * @author Marcello Mangione
 * @date 2024
 * 
 * Gestisce l'interfaccia utente completa del sistema di ricarica:
 * - Display LCD con informazioni in tempo reale
 * - Menu di configurazione avanzato
 * - Indicatori LED di stato
 * - Gestione pulsanti con menu navigabile
 * - Allarmi visivi e sonori
 * - Interfaccia web (opzionale)
 */

#ifndef CHARGER_DISPLAY_UI_H
#define CHARGER_DISPLAY_UI_H

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>
#include "supercap_charger.h"
#include "../core/config.h"

/**
 * @brief Stati del menu dell'interfaccia utente
 */
enum UIMenuState {
    MENU_MAIN_STATUS,        // Schermata principale con stato
    MENU_DETAILED_VOLTAGES,  // Tensioni dettagliate
    MENU_CURRENT_POWER,      // Corrente e potenza
    MENU_TEMPERATURE,        // Temperature sistema
    MENU_TIMING_PROGRESS,    // Timing e progresso
    MENU_CONFIGURATION,      // Menu configurazione
    MENU_SET_TARGET_VOLTAGE, // Impostazione tensione target
    MENU_SET_CURRENT_LIMIT,  // Impostazione limite corrente
    MENU_SET_TEMP_LIMIT,     // Impostazione limite temperatura
    MENU_CALIBRATION,        // Menu calibrazione
    MENU_DIAGNOSTICS,        // Diagnostica sistema
    MENU_STATISTICS,         // Statistiche utilizzo
    MENU_ALARMS_HISTORY,     // Storico allarmi
    MENU_FACTORY_RESET,      // Reset di fabbrica
    MENU_TOTAL_COUNT         // Numero totale di menu
};

/**
 * @brief Tipi di allarme del sistema
 */
enum AlarmType {
    ALARM_NONE,
    ALARM_OVERCURRENT,
    ALARM_OVERVOLTAGE,
    ALARM_OVERTEMPERATURE,
    ALARM_UNDERVOLTAGE_BATTERY,
    ALARM_CHARGING_TIMEOUT,
    ALARM_HARDWARE_FAILURE,
    ALARM_TOTAL_COUNT
};

/**
 * @brief Struttura per memorizzare un allarme
 */
struct AlarmRecord {
    AlarmType type;
    unsigned long timestamp;
    float value;
    String description;
    bool acknowledged;
};

/**
 * @brief Struttura per le statistiche di utilizzo
 */
struct UsageStatistics {
    uint32_t total_charge_cycles;
    uint32_t total_operation_hours;
    uint32_t successful_charges;
    uint32_t failed_charges;
    float total_energy_transferred; // kWh
    float max_current_recorded;
    float max_voltage_recorded;
    float max_temperature_recorded;
    uint32_t last_maintenance_hours;
    AlarmRecord recent_alarms[10];
    uint8_t alarm_count;
};

/**
 * @brief Configurazione dell'interfaccia utente
 */
struct UIConfig {
    bool backlight_auto = true;      // Retroilluminazione automatica
    uint8_t backlight_timeout = 30;  // Timeout retroilluminazione (secondi)
    uint8_t contrast = 128;          // Contrasto display (0-255)
    bool beep_enabled = true;        // Segnalazioni acustiche
    uint8_t beep_volume = 128;       // Volume beep (0-255)
    bool auto_scroll = true;         // Scorrimento automatico pagine
    uint8_t scroll_interval = 5;     // Intervallo scorrimento (secondi)
    bool show_graphs = true;         // Mostra grafici trend
    String language = "IT";          // Lingua interfaccia
};

/**
 * @brief Classe per la gestione completa dell'interfaccia utente
 */
class ChargerDisplayUI {
public:
    /**
     * @brief Costruttore per l'interfaccia utente
     * @param charger_ptr Puntatore al sistema di ricarica
     * @param lcd_address Indirizzo I2C del display LCD
     * @param lcd_cols Numero di colonne del display
     * @param lcd_rows Numero di righe del display
     */
    ChargerDisplayUI(SupercapCharger* charger_ptr, uint8_t lcd_address = 0x27, 
                     uint8_t lcd_cols = 20, uint8_t lcd_rows = 4);

    /**
     * @brief Inizializza l'interfaccia utente
     * @return true se inizializzazione riuscita
     */
    bool begin();

    /**
     * @brief Aggiornamento principale dell'interfaccia (chiamare nel loop)
     */
    void update();

    /**
     * @brief Gestisce la pressione del pulsante KEY1 (navigazione menu)
     */
    void handleKey1Press();

    /**
     * @brief Gestisce la pressione del pulsante KEY2 (selezione/conferma)
     */
    void handleKey2Press();

    /**
     * @brief Gestisce la pressione prolungata del pulsante KEY1 (menu rapido)
     */
    void handleKey1LongPress();

    /**
     * @brief Gestisce la pressione prolungata del pulsante KEY2 (azioni rapide)
     */
    void handleKey2LongPress();

    /**
     * @brief Forza l'aggiornamento del display
     */
    void forceDisplayUpdate();

    /**
     * @brief Mostra un messaggio temporaneo
     * @param message Messaggio da mostrare
     * @param duration_ms Durata in millisecondi
     */
    void showTemporaryMessage(const String& message, uint16_t duration_ms = 2000);

    /**
     * @brief Mostra un allarme sul display
     * @param alarm_type Tipo di allarme
     * @param value Valore associato all'allarme
     */
    void showAlarm(AlarmType alarm_type, float value = 0.0f);

    /**
     * @brief Conferma/riconosce l'allarme corrente
     */
    void acknowledgeAlarm();

    /**
     * @brief Ottiene le statistiche di utilizzo
     * @return Struttura con le statistiche
     */
    const UsageStatistics& getStatistics() const;

    /**
     * @brief Resetta le statistiche
     */
    void resetStatistics();

    /**
     * @brief Salva la configurazione corrente
     * @return true se salvataggio riuscito
     */
    bool saveConfiguration();

    /**
     * @brief Carica la configurazione salvata
     * @return true se caricamento riuscito
     */
    bool loadConfiguration();

    /**
     * @brief Esegue il reset di fabbrica
     * @return true se reset riuscito
     */
    bool factoryReset();

    /**
     * @brief Genera dati JSON per interfaccia web
     * @return String JSON con tutti i dati
     */
    String generateWebJSON();

    /**
     * @brief Processa comandi JSON dall'interfaccia web
     * @param json_command Comando in formato JSON
     * @return Risposta in formato JSON
     */
    String processWebCommand(const String& json_command);

private:
    // Hardware
    SupercapCharger* _charger;
    LiquidCrystal_I2C* _lcd;
    uint8_t _lcd_cols, _lcd_rows;

    // Stato interfaccia
    UIMenuState _current_menu;
    UIConfig _ui_config;
    UsageStatistics _statistics;
    
    // Timing
    unsigned long _last_display_update;
    unsigned long _last_key_check;
    unsigned long _last_auto_scroll;
    unsigned long _last_statistics_update;
    unsigned long _backlight_timeout_start;
    
    // Stati display
    bool _display_needs_update;
    bool _backlight_on;
    bool _showing_temporary_message;
    String _temp_message;
    unsigned long _temp_message_end;
    
    // Allarmi
    bool _alarm_active;
    AlarmType _current_alarm;
    unsigned long _alarm_start_time;
    bool _alarm_acknowledged;
    
    // Navigazione menu
    uint8_t _menu_selection;
    uint8_t _config_value;
    bool _in_edit_mode;
    
    // Caratteri personalizzati LCD
    void createCustomCharacters();
    
    // === GESTIONE DISPLAY ===
    
    /**
     * @brief Aggiorna il contenuto del display
     */
    void updateDisplay();
    
    /**
     * @brief Mostra la schermata principale
     */
    void showMainStatus();
    
    /**
     * @brief Mostra le tensioni dettagliate
     */
    void showDetailedVoltages();
    
    /**
     * @brief Mostra corrente e potenza
     */
    void showCurrentPower();
    
    /**
     * @brief Mostra temperature
     */
    void showTemperature();
    
    /**
     * @brief Mostra timing e progresso
     */
    void showTimingProgress();
    
    /**
     * @brief Mostra menu configurazione
     */
    void showConfiguration();
    
    /**
     * @brief Mostra impostazione tensione target
     */
    void showSetTargetVoltage();
    
    /**
     * @brief Mostra impostazione limite corrente
     */
    void showSetCurrentLimit();
    
    /**
     * @brief Mostra impostazione limite temperatura
     */
    void showSetTempLimit();
    
    /**
     * @brief Mostra menu calibrazione
     */
    void showCalibration();
    
    /**
     * @brief Mostra diagnostica
     */
    void showDiagnostics();
    
    /**
     * @brief Mostra statistiche
     */
    void showStatistics();
    
    /**
     * @brief Mostra storico allarmi
     */
    void showAlarmsHistory();
    
    /**
     * @brief Mostra conferma reset di fabbrica
     */
    void showFactoryReset();
    
    // === GESTIONE MENU ===
    
    /**
     * @brief Naviga al menu successivo
     */
    void nextMenu();
    
    /**
     * @brief Naviga al menu precedente
     */
    void previousMenu();
    
    /**
     * @brief Entra in modalità modifica
     */
    void enterEditMode();
    
    /**
     * @brief Esce dalla modalità modifica
     */
    void exitEditMode();
    
    /**
     * @brief Incrementa valore in modalità modifica
     */
    void incrementValue();
    
    /**
     * @brief Decrementa valore in modalità modifica
     */
    void decrementValue();
    
    /**
     * @brief Conferma modifica corrente
     */
    void confirmEdit();
    
    // === GESTIONE ALLARMI ===
    
    /**
     * @brief Aggiunge un allarme allo storico
     * @param type Tipo di allarme
     * @param value Valore associato
     * @param description Descrizione personalizzata
     */
    void addAlarmToHistory(AlarmType type, float value, const String& description);
    
    /**
     * @brief Ottiene la descrizione di un allarme
     * @param type Tipo di allarme
     * @return Stringa descrittiva
     */
    String getAlarmDescription(AlarmType type);
    
    /**
     * @brief Gestisce la visualizzazione dell'allarme attivo
     */
    void handleActiveAlarm();
    
    /**
     * @brief Emette segnale acustico
     * @param pattern Pattern del beep (1=breve, 2=lungo)
     */
    void beep(uint8_t pattern = 1);
    
    // === GESTIONE RETROILLUMINAZIONE ===
    
    /**
     * @brief Accende la retroilluminazione
     */
    void backlightOn();
    
    /**
     * @brief Spegne la retroilluminazione
     */
    void backlightOff();
    
    /**
     * @brief Gestisce il timeout della retroilluminazione
     */
    void handleBacklightTimeout();
    
    // === UTILITÀ DISPLAY ===
    
    /**
     * @brief Pulisce una riga del display
     * @param row Numero riga (0-based)
     */
    void clearRow(uint8_t row);
    
    /**
     * @brief Centra testo su una riga
     * @param text Testo da centrare
     * @param row Numero riga
     */
    void centerText(const String& text, uint8_t row);
    
    /**
     * @brief Mostra barra di progresso
     * @param row Riga dove mostrare la barra
     * @param percentage Percentuale (0-100)
     * @param width Larghezza barra in caratteri
     */
    void showProgressBar(uint8_t row, float percentage, uint8_t width = 16);
    
    /**
     * @brief Formatta tempo in stringa leggibile
     * @param seconds Secondi da formattare
     * @return Stringa formattata (es. "2h 15m")
     */
    String formatTime(uint32_t seconds);
    
    /**
     * @brief Formatta valore con unità di misura
     * @param value Valore numerico
     * @param unit Unità di misura
     * @param decimals Numero di decimali
     * @return Stringa formattata
     */
    String formatValue(float value, const String& unit, uint8_t decimals = 1);
    
    /**
     * @brief Crea icona di stato
     * @param status_ok true se stato OK
     * @return Carattere dell'icona
     */
    char getStatusIcon(bool status_ok);
    
    // === STATISTICHE E LOGGING ===
    
    /**
     * @brief Aggiorna le statistiche di utilizzo
     */
    void updateStatistics();
    
    /**
     * @brief Salva le statistiche in memoria persistente
     */
    void saveStatistics();
    
    /**
     * @brief Carica le statistiche dalla memoria
     */
    void loadStatistics();
    
    // === GESTIONE WEB/JSON ===
    
    /**
     * @brief Crea oggetto JSON con stato corrente
     * @param doc Documento JSON da popolare
     */
    void populateStatusJSON(JsonDocument& doc);
    
    /**
     * @brief Crea oggetto JSON con configurazione
     * @param doc Documento JSON da popolare
     */
    void populateConfigJSON(JsonDocument& doc);
    
    /**
     * @brief Crea oggetto JSON con statistiche
     * @param doc Documento JSON da popolare
     */
    void populateStatisticsJSON(JsonDocument& doc);
};

// === COSTANTI INTERFACCIA ===

// Caratteri personalizzati per LCD
constexpr uint8_t CHAR_BATTERY_EMPTY = 0;
constexpr uint8_t CHAR_BATTERY_HALF = 1;
constexpr uint8_t CHAR_BATTERY_FULL = 2;
constexpr uint8_t CHAR_SOLAR = 3;
constexpr uint8_t CHAR_PLUG = 4;
constexpr uint8_t CHAR_ARROW_UP = 5;
constexpr uint8_t CHAR_ARROW_DOWN = 6;
constexpr uint8_t CHAR_THERMOMETER = 7;

// Timing interfaccia utente
constexpr uint16_t UI_UPDATE_INTERVAL = 500;        // ms
constexpr uint16_t KEY_DEBOUNCE_TIME = 50;          // ms
constexpr uint16_t KEY_LONG_PRESS_TIME = 1000;     // ms
constexpr uint16_t AUTO_SCROLL_INTERVAL = 5000;    // ms
constexpr uint16_t ALARM_BLINK_INTERVAL = 500;     // ms
constexpr uint16_t BACKLIGHT_TIMEOUT = 30000;      // ms

// Limiti configurazione
constexpr float MIN_TARGET_VOLTAGE = 5.0f;         // V
constexpr float MAX_TARGET_VOLTAGE = 15.0f;        // V - LIMITE ASSOLUTO HARDWARE
constexpr float MIN_CURRENT_LIMIT = 1.0f;          // A
constexpr float MAX_CURRENT_LIMIT = 25.0f;         // A
constexpr float MIN_TEMP_LIMIT = 40.0f;            // °C
constexpr float MAX_TEMP_LIMIT = 90.0f;            // °C

// Patterns beep
constexpr uint8_t BEEP_KEY_PRESS = 1;
constexpr uint8_t BEEP_ALARM = 2;
constexpr uint8_t BEEP_ERROR = 3;
constexpr uint8_t BEEP_SUCCESS = 4;

#endif // CHARGER_DISPLAY_UI_H