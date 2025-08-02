/**
 * @file lcd_display.h
 * @brief Gestione del display LCD 16x2 I2C
 * @details Implementa un'interfaccia per visualizzare gli status del sistema su display LCD
 */

#ifndef LCD_DISPLAY_H
#define LCD_DISPLAY_H

#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

/**
 * @brief Test per verificare se un dispositivo risponde a un indirizzo I2C
 * @param addr Indirizzo da testare
 * @return true se il dispositivo risponde, false altrimenti
 */
bool i2CAddrTest(uint8_t addr);

/**
 * @class LCDDisplay
 * @brief Gestisce la visualizzazione delle informazioni sul display LCD 16x2
 */
class LCDDisplay {
public:
    /**
     * @brief Costruttore della classe
     * @param sda_pin Pin GPIO per SDA (default GPIO6)
     * @param scl_pin Pin GPIO per SCL (default GPIO7)
     * @param lcd_addr Indirizzo I2C del display (default 0x27)
     * @param lcd_cols Numero di colonne del display (default 16)
     * @param lcd_rows Numero di righe del display (default 2)
     */
    LCDDisplay(uint8_t sda_pin = 6, uint8_t scl_pin = 7, uint8_t lcd_addr = 0x27, 
               uint8_t lcd_cols = 16, uint8_t lcd_rows = 2);
    
    /**
     * @brief Inizializza il display LCD
     * @return true se l'inizializzazione è avvenuta con successo
     */
    bool begin();
    
    /**
     * @brief Crea i caratteri personalizzati nella CGRAM
     */
    void createCustomChars();
    
    /**
     * @brief Aggiorna le informazioni visualizzate sul display
     * @param batteryVoltage Tensione della batteria
     * @param current Corrente
     * @param solarVoltage Tensione del pannello solare
     * @param supercapVoltage Tensione dei supercondensatori
     * @param temperatures Array con le temperature dei sensori
     * @param powerState Stato di accensione del sistema
     */
    void updateStatus(float batteryVoltage, float current, 
                      float solarVoltage, float supercapVoltage,
                      const std::vector<float>& temperatures, 
                      bool powerState);
    
    /**
     * @brief Mostra un messaggio di avvio sul display
     * @param ssid SSID della rete WiFi
     * @param ip Indirizzo IP
     */
    void showStartupInfo(const String& ssid, const String& ip);
    
    /**
     * @brief Mostra un messaggio personalizzato sul display
     * @param line1 Testo per la prima riga
     * @param line2 Testo per la seconda riga
     */
    void showMessage(const String& line1, const String& line2 = "");
    
    /**
     * @brief Mostra solo i dati elettrici sul display (modalità 1)
     * @param batteryVoltage Tensione della batteria
     * @param current Corrente
     * @param solarVoltage Tensione del pannello solare
     * @param supercapVoltage Tensione dei supercondensatori
     */
    void showElectricalData(float batteryVoltage, float current, 
                           float solarVoltage, float supercapVoltage);
    
    /**
     * @brief Mostra solo le temperature sul display (modalità 2)
     * @param temperatures Array con le temperature dei sensori
     */
    void showTemperatures(const std::vector<float>& temperatures);
    
    /**
     * @brief Mostra lo stato del sistema sul display (modalità 3)
     * @param powerState Stato di accensione del sistema
     */
    void showSystemState(bool powerState);
    
    /**
     * @brief Mostra le informazioni del sistema di ricarica (modalità 4)
     */
    void showChargingStatus();
    
    /**
     * @brief Gestisce la rotazione automatica delle modalità (chiamata dal main loop)
     * @return true se è avvenuto un cambio di modalità, false altrimenti
     */
    bool handleAutoRotation();
    
    /**
     * @brief Cambia ciclicamente la modalità di visualizzazione
     */
    void cycleDisplayMode();
    
    /**
     * @brief Cancella il display
     */
    void clear();
    
    /**
     * @brief Attiva la retroilluminazione del display
     */
    void backlightOn();
    
    /**
     * @brief Disattiva la retroilluminazione del display
     */
    void backlightOff();

    /**
     * @brief Gestisce la pressione del tasto KEY1 (navigazione/incremento)
     */
    void handleKey1Press();

    /**
     * @brief Gestisce la pressione del tasto KEY2 (selezione/conferma)
     */
    void handleKey2Press();

    /**
     * @brief Gestisce la pressione prolungata del tasto KEY1
     */
    void handleKey1LongPress();

    /**
     * @brief Gestisce la pressione prolungata del tasto KEY2
     */
    void handleKey2LongPress();

    /**
     * @brief Aggiornamento principale dell'interfaccia (chiamare nel loop)
     */
    void update();

    /**
     * @brief Verifica se il display è in modalità configurazione
     * @return true se in modalità configurazione, false altrimenti
     */
    bool isInConfigMode() const { return _in_config_mode; }

    /**
     * @brief Verifica se è richiesto un aggiornamento immediato del display
     * @return true se richiesto aggiornamento immediato, false altrimenti
     */
    bool needsImmediateUpdate() { 
        bool result = _force_immediate_update;
        _force_immediate_update = false; // Reset del flag dopo la lettura
        return result;
    }

    /**
     * @brief Entra in modalità configurazione isolata (come test_display_tasti)
     * Questa modalità isola completamente il display e i tasti dal main loop
     */
    void enterIsolatedConfigMode();

    /**
     * @brief Mostra un messaggio temporaneo non bloccante
     * @param line1 Prima riga del messaggio
     * @param line2 Seconda riga del messaggio (opzionale)
     * @param duration_ms Durata del messaggio in millisecondi (default: 2000ms)
     */
    void showTemporaryMessage(const String& line1, const String& line2 = "", unsigned long duration_ms = 2000);

private:
    LiquidCrystal_I2C lcd; ///< Oggetto display LCD
    uint8_t _sda_pin;      ///< Pin GPIO per SDA
    uint8_t _scl_pin;      ///< Pin GPIO per SCL
    uint8_t _display_mode; ///< Modalità di visualizzazione attuale (1-4)
    uint8_t _lcd_addr;     ///< Indirizzo I2C del display
    
    unsigned long _lastModeChange; ///< Timestamp dell'ultimo cambio modalità
    static const unsigned long ROTATION_INTERVAL = 250; ///< Intervallo rotazione in ms (super veloce)
    
    // Gestione menu e tasti
    uint8_t _current_menu;              ///< Menu attuale (0=status, 1=config, 2=info)
    bool _in_config_mode;               ///< Flag modalità configurazione
    uint8_t _config_item;               ///< Elemento di configurazione selezionato
    float _config_value;                ///< Valore in modifica
    bool _config_editing;               ///< Flag modifica in corso
    unsigned long _last_key_press;      ///< Timestamp ultima pressione tasto
    
    // Gestione messaggi temporanei
    bool _showing_temp_message;         ///< Flag messaggio temporaneo attivo
    String _temp_message_line1;         ///< Prima riga messaggio temporaneo
    String _temp_message_line2;         ///< Seconda riga messaggio temporaneo
    unsigned long _temp_message_start;  ///< Timestamp inizio messaggio temporaneo
    unsigned long _temp_message_duration; ///< Durata messaggio temporaneo (ms)
    
    bool _force_immediate_update;        ///< Flag richiesta aggiornamento immediato
    
    /**
     * @brief Formatta una tensione per visualizzarla sul display
     * @param voltage Tensione da formattare
     * @return Stringa formattata
     */
    String formatVoltage(float voltage);
    
    /**
     * @brief Formatta una corrente per visualizzarla sul display
     * @param current Corrente da formattare
     * @return Stringa formattata
     */
    String formatCurrent(float current);
    
    /**
     * @brief Formatta una temperatura per visualizzarla sul display
     * @param temperature Temperatura da formattare
     * @return Stringa formattata
     */
    String formatTemperature(float temperature);
    
    /**
     * @brief Mostra il menu attuale
     */
    void showCurrentMenu();
    
    /**
     * @brief Mostra il menu di configurazione
     */
    void showConfigMenu();
    
    /**
     * @brief Mostra il menu informazioni
     */
    void showInfoMenu();
    
    /**
     * @brief Carica il valore di configurazione attuale
     */
    void loadConfigValue();
    
    /**
     * @brief Salva il valore di configurazione modificato
     */
    void saveConfigValue();
};

/// Istanza globale del gestore display LCD
extern LCDDisplay lcdDisplay;

#endif // LCD_DISPLAY_H 