/**
 * @file lcd_display.cpp
 * @brief Implementazione della gestione del display LCD 16x2 I2C
 */

#include "lcd_display.h"
#include "../supercap_charger_integration.h"
#include "../storage/storage_manager.h"
#include "../utils/debug_utils.h"
#include <Arduino.h>
#include <Wire.h>

// Versione del software
#define SOFTWARE_VERSION "v1.0.0"

// Intervallo di rotazione automatica tra le modalità (in ms)
#define DISPLAY_ROTATION_INTERVAL 1500

// Indici dei caratteri personalizzati
#define SYMBOL_BATTERY     0
#define SYMBOL_SOLAR       1
#define SYMBOL_SUPERCAP    2
#define SYMBOL_TEMPERATURE 3
#define SYMBOL_CURRENT     4
#define SYMBOL_VOLTAGE     5
#define SYMBOL_POWER       6
#define SYMBOL_ARROW       7

// Caratteri personalizzati per il display
uint8_t char_battery[8] = {0x0E, 0x1B, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1F};
uint8_t char_solar[8] = {0x15, 0x0E, 0x1F, 0x0E, 0x1F, 0x0E, 0x15, 0x00};
uint8_t char_temp[8] = {0x04, 0x0A, 0x0A, 0x0E, 0x0E, 0x1F, 0x1F, 0x0E};
uint8_t char_current[8] = {0x01, 0x03, 0x05, 0x09, 0x09, 0x05, 0x03, 0x01};
uint8_t char_voltage[8] = {0x00, 0x0A, 0x1F, 0x1F, 0x0E, 0x04, 0x00, 0x00};
uint8_t char_power[8] = {0x0C, 0x12, 0x12, 0x0C, 0x00, 0x1E, 0x00, 0x1E};
uint8_t char_supercap[8] = {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E, 0x00};
uint8_t char_arrow[8] = {0x00, 0x04, 0x06, 0x1F, 0x1F, 0x06, 0x04, 0x00};

// Istanza globale del gestore display LCD
LCDDisplay lcdDisplay;

// Puntatore statico per accesso dal callback del timer
static LCDDisplay* _instance = nullptr;

// Istanza globale per main loop

/**
 * @brief Costruttore della classe LCDDisplay
 */
LCDDisplay::LCDDisplay(uint8_t sda_pin, uint8_t scl_pin, uint8_t lcd_addr, 
                      uint8_t lcd_cols, uint8_t lcd_rows) 
    : lcd(lcd_addr, lcd_cols, lcd_rows), 
      _sda_pin(sda_pin), 
      _scl_pin(scl_pin),
      _display_mode(1), // Modalità 1 come predefinita
      _lcd_addr(lcd_addr), // Memorizza l'indirizzo
      _lastModeChange(0), // Inizializza il timer
      _current_menu(0),
      _in_config_mode(false),
      _config_item(0),
      _config_value(0.0f),
      _config_editing(false),
      _last_key_press(0),
      _showing_temp_message(false),
      _temp_message_line1(""),
      _temp_message_line2(""),
      _temp_message_start(0),
      _temp_message_duration(0),
      _force_immediate_update(false)
{
    _instance = this;
}

/**
 * @brief Inizializza il display LCD
 */
bool LCDDisplay::begin() {
    Serial.println("\n=== INIZIALIZZAZIONE DISPLAY LCD I2C ===");
    
    // Configura i pin I2C
    Serial.print("Configurazione I2C su pin SDA=");
    Serial.print(_sda_pin);
    Serial.print(", SCL=");
    Serial.println(_scl_pin);
    
    // Inizializza Wire con i pin specificati
    Wire.begin(_sda_pin, _scl_pin);
    
    // Aggiungi un delay per stabilizzare il bus I2C
    delay(100);
    
    // Prova prima con l'indirizzo 0x27
    Serial.println("Test indirizzo I2C 0x27...");
    bool addr27Works = i2CAddrTest(0x27);
    
    // Se 0x27 non funziona, prova con 0x3F
    if (!addr27Works) {
        Serial.println("Indirizzo 0x27 non risponde, provo 0x3F...");
        bool addr3FWorks = i2CAddrTest(0x3F);
        
        if (addr3FWorks) {
            Serial.println("Display trovato all'indirizzo 0x3F");
            _lcd_addr = 0x3F;
            lcd = LiquidCrystal_I2C(0x3F, 16, 2);
        } else {
            // Scansione di tutti gli indirizzi per debug
            Serial.println("Scansione completa di tutti i dispositivi I2C sul bus...");
            bool foundDevice = false;
            for (byte address = 1; address < 127; address++) {
                if (i2CAddrTest(address)) {
                    Serial.print("Dispositivo I2C trovato all'indirizzo 0x");
                    if (address < 16) Serial.print("0");
                    Serial.println(address, HEX);
                    foundDevice = true;
                    
                    // Aggiorna l'indirizzo LCD se è diverso
                    if (address != _lcd_addr) {
                        _lcd_addr = address;
                        lcd = LiquidCrystal_I2C(_lcd_addr, 16, 2);
                    }
                    break;
                }
            }
            
            if (!foundDevice) {
                Serial.println("ERRORE: Nessun dispositivo I2C trovato!");
                Serial.println("Verificare i collegamenti SDA/SCL e l'alimentazione.");
                return false;
            }
        }
    } else {
        Serial.println("Display trovato all'indirizzo 0x27");
    }
    
    // Ora che abbiamo trovato l'indirizzo giusto, inizializziamo il display
    Serial.print("Inizializzazione display all'indirizzo 0x");
    if (_lcd_addr < 16) Serial.print("0");
    Serial.println(_lcd_addr, HEX);
    
    // Inizializza il display
    lcd.init();
    lcd.backlight();
    
    // Crea i caratteri personalizzati
    createCustomChars();
    
    // Schermata di avvio con nome e versione
    Serial.println("Visualizzazione schermata di avvio...");
    
    // Effetto di avvio animato
    lcd.clear();
    
    // Nome centrato
    lcd.setCursor((16 - 9) / 2, 0); // 9 = lunghezza di "SonicBoom"
    lcd.print("SonicBoom");
    
    // Versione centrata
    String versionStr = SOFTWARE_VERSION;
    lcd.setCursor((16 - versionStr.length()) / 2, 1);
    lcd.print(versionStr);
    
    // Attendi 2 secondi con la schermata di avvio
    delay(2000);
    
    // Inizializza il timestamp per rotazione basata su main loop
    _lastModeChange = millis();
    
    Serial.println("Display LCD inizializzato correttamente");
    Serial.println("======================================");
    return true;
}

/**
 * @brief Crea i caratteri personalizzati nella CGRAM
 */
void LCDDisplay::createCustomChars() {
    lcd.createChar(SYMBOL_BATTERY, const_cast<uint8_t*>(char_battery));
    lcd.createChar(SYMBOL_SOLAR, const_cast<uint8_t*>(char_solar));
    lcd.createChar(SYMBOL_SUPERCAP, const_cast<uint8_t*>(char_supercap));
    lcd.createChar(SYMBOL_TEMPERATURE, const_cast<uint8_t*>(char_temp));
    lcd.createChar(SYMBOL_CURRENT, const_cast<uint8_t*>(char_current));
    lcd.createChar(SYMBOL_VOLTAGE, const_cast<uint8_t*>(char_voltage));
    lcd.createChar(SYMBOL_POWER, const_cast<uint8_t*>(char_power));
    lcd.createChar(SYMBOL_ARROW, const_cast<uint8_t*>(char_arrow));
}

/**
 * @brief Test per verificare se un dispositivo risponde a un indirizzo I2C
 * @param addr Indirizzo da testare
 * @return true se il dispositivo risponde, false altrimenti
 */
bool i2CAddrTest(uint8_t addr) {
    Wire.beginTransmission(addr);
    byte error = Wire.endTransmission();
    return (error == 0);
}

/**
 * @brief Aggiorna le informazioni visualizzate sul display
 */
void LCDDisplay::updateStatus(float batteryVoltage, float current, 
                              float solarVoltage, float supercapVoltage,
                              const std::vector<float>& temperatures, 
                              bool powerState) {
    LCD_DEBUG_INFO("=== updateStatus() chiamata ===");
    LCD_DEBUG_INFO("Modalità attuale: " + String(_display_mode));
    
    // Se siamo in modalità configurazione, non aggiornare il display
    if (_in_config_mode) {
        return;
    }
    
    switch (_display_mode) {
        case 1:
            LCD_DEBUG_INFO("Visualizzazione dati elettrici (modalità 1)");
            showElectricalData(batteryVoltage, current, solarVoltage, supercapVoltage);
            break;
        case 2:
            LCD_DEBUG_INFO("Visualizzazione temperature (modalità 2)");
            showTemperatures(temperatures);
            break;
        case 4:
            LCD_DEBUG_INFO("Visualizzazione stato ricarica (modalità 4)");
            showChargingStatus();
            break;
        default:
            LCD_DEBUG_INFO("Modalità default - dati elettrici");
            showElectricalData(batteryVoltage, current, solarVoltage, supercapVoltage);
            break;
    }
}

/**
 * @brief Mostra le informazioni di avvio sul display
 */
void LCDDisplay::showStartupInfo(const String& ssid, const String& ip) {
    lcd.clear();
    lcd.setCursor(0, 0);
    
    // Verifica se il SSID è troppo lungo e lo tronca se necessario
    String displaySsid = ssid;
    if (displaySsid.length() > 16) {
        displaySsid = displaySsid.substring(0, 13) + "...";
    }
    
    lcd.print(displaySsid);
    lcd.setCursor(0, 1);
    lcd.print(ip);
}

/**
 * @brief Mostra un messaggio personalizzato sul display
 */
void LCDDisplay::showMessage(const String& line1, const String& line2) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(line1);
    
    if (line2.length() > 0) {
        lcd.setCursor(0, 1);
        lcd.print(line2);
    }
}

/**
 * @brief Mostra un messaggio temporaneo non bloccante
 */
void LCDDisplay::showTemporaryMessage(const String& line1, const String& line2, unsigned long duration_ms) {
    LCD_DEBUG_INFO("🚀 === SHOW TEMPORARY MESSAGE CHIAMATO ===");
    LCD_DEBUG_INFO("  Line1: '" + line1 + "'");
    LCD_DEBUG_INFO("  Line2: '" + line2 + "'");
    LCD_DEBUG_INFO("  Duration: " + String(duration_ms) + "ms");
    LCD_DEBUG_INFO("  Timestamp start: " + String(millis()) + "ms");
    
    _showing_temp_message = true;
    _temp_message_line1 = line1;
    _temp_message_line2 = line2;
    _temp_message_start = millis();
    _temp_message_duration = duration_ms;
    
    LCD_DEBUG_INFO("  Variabili impostate:");
    LCD_DEBUG_INFO("    _showing_temp_message = " + String(_showing_temp_message ? "true" : "false"));
    LCD_DEBUG_INFO("    _temp_message_start = " + String(_temp_message_start));
    LCD_DEBUG_INFO("    _temp_message_duration = " + String(_temp_message_duration));
    
    // Mostra immediatamente il messaggio
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(_temp_message_line1);
    
    if (_temp_message_line2.length() > 0) {
        lcd.setCursor(0, 1);
        lcd.print(_temp_message_line2);
    }
    
    LCD_DEBUG_INFO("✅ Messaggio mostrato sul display LCD");
    LCD_DEBUG_INFO("=======================================");
}

/**
 * @brief Mostra solo i dati elettrici sul display (modalità 1)
 */
void LCDDisplay::showElectricalData(float batteryVoltage, float current, 
                                  float solarVoltage, float supercapVoltage) {
    
    // *** LOG TRACCIAMENTO: VALORI CHE ARRIVANO AL DISPLAY ***
    LCD_DEBUG_INFO("📺 DISPLAY LCD: Ricevuti valori da SensorCache:");
    LCD_DEBUG_INFO("   batteryVoltage (raw): " + String(batteryVoltage, 3) + "V");
    LCD_DEBUG_INFO("   supercapVoltage (raw): " + String(supercapVoltage, 3) + "V");
    LCD_DEBUG_INFO("   current (raw): " + String(current, 3) + "A");
    LCD_DEBUG_INFO("   solarVoltage (raw): " + String(solarVoltage, 3) + "V");
    
    // Calcolo valori display
    String formatted_battery = formatVoltage(batteryVoltage);
    String formatted_supercap = formatVoltage(supercapVoltage * 1.0f);  // Rimosso fattore moltiplicazione
    String formatted_current = formatCurrent(current * 1.0);
    String formatted_solar = formatVoltage(solarVoltage);
    
    LCD_DEBUG_INFO("📺 DISPLAY LCD: Valori formattati per visualizzazione:");
    LCD_DEBUG_INFO("   Display 'C' (batteria): " + formatted_battery);
    LCD_DEBUG_INFO("   Display 'SC' (supercap): " + formatted_supercap + " [" + String(supercapVoltage, 3) + "V × 1.0]");
    LCD_DEBUG_INFO("   Display corrente: " + formatted_current);
    LCD_DEBUG_INFO("   Display solare: " + formatted_solar);
    
    lcd.clear();
    
    // Prima riga: Batteria e Corrente
    lcd.setCursor(0, 0);
    // Simbolo batteria
    lcd.write(SYMBOL_BATTERY);
    lcd.print(":");
    lcd.print(formatted_battery);
    // Corrente con "A" invece del simbolo personalizzato
    lcd.print(" A:");
    lcd.print(formatted_current);  // CALIBRAZIONE CORRENTE
    
    // Seconda riga: Solare e Supercap (Tensione di Uscita)
    lcd.setCursor(0, 1);
    // Simbolo solare
    lcd.write(SYMBOL_SOLAR);
    lcd.print(":");
    lcd.print(formatted_solar);
    // Simbolo supercap con uno spazio extra per allinearlo con la A sopra
    lcd.print("  ");
    lcd.write(SYMBOL_SUPERCAP);
    lcd.print(":");
    lcd.print(formatted_supercap);  // CALIBRAZIONE SUPERCAP
}

/**
 * @brief Mostra solo le temperature sul display (modalità 2)
 */
void LCDDisplay::showTemperatures(const std::vector<float>& temperatures) {
    lcd.clear();
    
    // Verifico se ci sono sensori disponibili
    if (temperatures.size() == 0 || (temperatures.size() > 0 && isnan(temperatures[0]))) {
        // Nessun sensore disponibile
        lcd.setCursor(0, 0);
        lcd.print("Temp: Nessun");    // 12 caratteri - OK
        lcd.setCursor(0, 1);
        lcd.print("sensore trovato"); // 15 caratteri - OK
        return;
    }
    
    // Prima riga: T1 inizia dalla colonna 9
    lcd.setCursor(0, 0);
    lcd.print("Temp"); // Testo "Temp" invece del simbolo
    lcd.print(": ");
    lcd.setCursor(9, 0); // T1 inizia dalla colonna 9
    lcd.print("T1:");
    if (!isnan(temperatures[0])) {
        lcd.print(String(temperatures[0], 1));
    } else {
        lcd.print("---");
    }
    
    // Seconda riga: T2:xx.x T3:xx.x
    lcd.setCursor(0, 1);
    
    // Sensore T2
    lcd.print("T2:");
    if (temperatures.size() > 1 && !isnan(temperatures[1])) {
        lcd.print(String(temperatures[1], 1));
    } else {
        lcd.print("---");
    }
    
    // Spazio di separazione, posiziono T3 in modo che sia allineato con T1
    lcd.setCursor(9, 1); // Allinea con T1 nella prima riga
    
    // Sensore T3
    lcd.print("T3:");
    if (temperatures.size() > 2 && !isnan(temperatures[2])) {
        lcd.print(String(temperatures[2], 1));
    } else {
        lcd.print("---");
    }
}

/**
 * @brief Mostra lo stato del sistema sul display (modalità 3)
 */
void LCDDisplay::showSystemState(bool powerState) {
    lcd.clear();
    
    // Versione compatta sulla prima riga
    lcd.setCursor(0, 0);
    lcd.print("SonicBoom ");
    lcd.print(SOFTWARE_VERSION);
    
    // Seconda riga: stato di alimentazione e uptime
    lcd.setCursor(0, 1);
    
    // Stato di alimentazione
    if (powerState) {
        lcd.print("ON ");
    } else {
        lcd.print("OFF ");
    }
    
    // Aggiunta dell'uptime in formato compatto (ore:minuti)
    unsigned long uptime = millis() / 1000; // uptime in secondi
    unsigned long hours = uptime / 3600;
    unsigned long minutes = (uptime % 3600) / 60;
    
    lcd.print("Up:");
    
    // Formatta ore e minuti
    if (hours < 10) lcd.print("0");
    lcd.print(hours);
    lcd.print(":");
    if (minutes < 10) lcd.print("0");
    lcd.print(minutes);
}

/**
 * @brief Mostra le informazioni del sistema di ricarica (modalità 4)
 */
void LCDDisplay::showChargingStatus() {
    lcd.clear();
    
    // Verifica se il sistema di ricarica è disponibile
    if (!charging_system_enabled || !supercap_charger) {
        lcd.setCursor(0, 0);
        lcd.print("Ricarica:");
        lcd.setCursor(0, 1);
        lcd.print("Non disponibile");
        return;
    }
    
    // Ottiene lo stato del sistema di ricarica
    const ChargerStatus& status = supercap_charger->getStatus();
    
    // Prima riga: solo stato (senza 'SonicBoom - ')
    lcd.setCursor(0, 0);
    lcd.print(supercap_charger->getStateDescription());
    
    // *** LOG TRACCIAMENTO: MODALITÀ 4 DISPLAY ***
    LCD_DEBUG_INFO("📺 DISPLAY LCD MODALITÀ 4: Valori SupercapCharger:");
    LCD_DEBUG_INFO("   status.supercap_voltage (raw): " + String(status.supercap_voltage, 3) + "V");
    
    String formatted_sc_voltage = formatVoltage(status.supercap_voltage * 1.0f);  // Rimosso fattore moltiplicazione
    LCD_DEBUG_INFO("   Display 'SC' (modalità 4): " + formatted_sc_voltage + " [" + String(status.supercap_voltage, 3) + "V × 1.0]");
    
    // Seconda riga: solo tensione supercap (senza target)
    lcd.setCursor(0, 1);
    lcd.print("SC:");
    lcd.print(formatted_sc_voltage);  // CALIBRAZIONE SUPERCAP
}

/**
 * @brief Gestisce la rotazione automatica delle modalità (chiamata dal main loop)
 * @return true se è avvenuto un cambio di modalità, false altrimenti
 */
bool LCDDisplay::handleAutoRotation() {
    unsigned long currentTime = millis();
    
    // Se siamo in modalità configurazione, ignora la rotazione automatica
    if (_in_config_mode) {
        LCD_DEBUG_VERBOSE("Rotazione automatica IGNORATA - modalità configurazione attiva");
        return false;
    }
    
    // *** DEBUG DETTAGLIATO CONTROLLO BLOCCO ROTAZIONE ***
    if (charging_system_enabled && supercap_charger) {
        const ChargerStatus& status = supercap_charger->getStatus();
        
        // Debug dettagliato ogni 30 secondi per ridurre spam
        static unsigned long lastBlockDebug = 0;
        if (currentTime - lastBlockDebug >= 30000) {
            LCD_DEBUG_INFO("🔍 DEBUG BLOCCO ROTAZIONE:");
            LCD_DEBUG_INFO("  charging_system_enabled: " + String(charging_system_enabled ? "TRUE" : "FALSE"));
            LCD_DEBUG_INFO("  supercap_charger: " + String(supercap_charger ? "VALID" : "NULL"));
            LCD_DEBUG_INFO("  status.state: " + String((int)status.state));
            LCD_DEBUG_INFO("  CHARGER_SYSTEM_DISABLED: " + String((int)CHARGER_SYSTEM_DISABLED));
            LCD_DEBUG_INFO("  Test bloccante: " + String(status.state == CHARGER_SYSTEM_DISABLED ? "SÌ (BLOCCATO)" : "NO (OK)"));
            lastBlockDebug = currentTime;
        }
        
        if (status.state == CHARGER_SYSTEM_DISABLED) {
            // Sistema disabilitato (chiave OFF) - forza modalità 4 e blocca rotazione
            if (_display_mode != 4) {
                LCD_DEBUG_INFO("🔑 CHIAVE OFF RILEVATA - Forzo modalità 4 e blocco rotazione");
                _display_mode = 4;
                _lastModeChange = currentTime;
                return true; // Cambio avvenuto
            }
            LCD_DEBUG_VERBOSE("🔑 CHIAVE OFF - Rotazione bloccata in modalità 4");
            return false; // Rimane in modalità 4, nessun cambio
        }
    }
    
    // Controlla se è tempo di cambiare modalità (intervallo ultra veloce)
    if (currentTime - _lastModeChange >= DISPLAY_ROTATION_INTERVAL) {
        uint8_t oldMode = _display_mode;
        
        // Passa automaticamente alla modalità successiva (saltando la 3)
        if (_display_mode == 1) {
            _display_mode = 2;
        } else if (_display_mode == 2) {
            _display_mode = 4;
        } else {
            _display_mode = 1;  // Torna alla 1
        }
        
        // Reset del timestamp
        _lastModeChange = currentTime;
        
        // *** FEEDBACK VISIVO IMMEDIATO ***
        // Lampeggia brevemente il display per dare feedback visivo
        lcd.noBacklight();
        lcd.backlight();  // Rimuovo delay per velocità massima
        
        LCD_DEBUG_INFO("*** ROTAZIONE MAIN LOOP: " + String(oldMode) + " -> " + String(_display_mode) + " ***");
        LCD_DEBUG_INFO("Prossimo cambio tra: " + String(ROTATION_INTERVAL) + "ms");
        
        return true; // Cambio avvenuto
    }
    
    return false; // Nessun cambio
}

/**
 * @brief Cambia ciclicamente la modalità di visualizzazione
 */
void LCDDisplay::cycleDisplayMode() {
    // Rotazione solo tra modalità 1, 2, 4 (saltando la 3)
    if (_display_mode == 1) {
        _display_mode = 2;
    } else if (_display_mode == 2) {
        _display_mode = 4;
    } else {
        _display_mode = 1;
    }
    
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Modalita: ");      // 10 caratteri - OK
    lcd.print(_display_mode);
    
    lcd.setCursor(0, 1);
    switch (_display_mode) {
        case 1:
            lcd.print("Dati Elettrici"); // 14 caratteri - OK
            break;
        case 2:
            lcd.print("Temperature");    // 11 caratteri - OK
            break;
        case 4:
            lcd.print("Ricarica SC");    // 11 caratteri - OK
            break;
        default:
            lcd.print("Errore");         // 6 caratteri - OK
            break;
    }
    
    delay(1000); // Mostra brevemente la modalità
}

/**
 * @brief Cancella il display
 */
void LCDDisplay::clear() {
    lcd.clear();
}

/**
 * @brief Formatta una tensione per visualizzarla sul display
 */
String LCDDisplay::formatVoltage(float voltage) {
    if (isnan(voltage)) return "---";
    
    // Formatta con un decimale
    char buffer[6];
    snprintf(buffer, sizeof(buffer), "%.1fV", voltage);
    return String(buffer);
}

/**
 * @brief Formatta una corrente per visualizzarla sul display
 */
String LCDDisplay::formatCurrent(float current) {
    if (isnan(current)) return "---";
    
    // Formatta con un decimale
    char buffer[6];
    snprintf(buffer, sizeof(buffer), "%.1fA", current);
    return String(buffer);
}

/**
 * @brief Formatta una temperatura per visualizzarla sul display
 */
String LCDDisplay::formatTemperature(float temperature) {
    if (isnan(temperature)) return "---";
    
    // Formatta con un decimale
    char buffer[6];
    snprintf(buffer, sizeof(buffer), "%.1f", temperature);
    return String(buffer);
}

/**
 * @brief Riattiva completamente il display (display + backlight)
 */
void LCDDisplay::backlightOn() {
    lcd.display();      // Riattiva il display
    lcd.backlight();    // Riattiva la retroilluminazione
    Serial.println("Display LCD riattivato completamente (display + backlight)");
}

/**
 * @brief Disattiva completamente il display (backlight + display)
 */
void LCDDisplay::backlightOff() {
    lcd.noBacklight();  // Spegne la retroilluminazione
    lcd.noDisplay();    // Spegne completamente il display
    lcd.clear();        // Cancella il contenuto per sicurezza
    Serial.println("Display LCD spento completamente (backlight + display + clear)");
}

void LCDDisplay::handleKey1Press() {
    LCD_DEBUG_INFO("KEY1 premuto");
    _last_key_press = millis();
    
    if (_in_config_mode) {
        if (_config_editing) {
            // INCREMENTA valore in modifica
            switch (_config_item) {
                case 0: // Tensione minima (riattivazione) (5.0-15.0V, step 0.1V) - ABBASSATO DA 10V
                    _config_value = constrain(_config_value + 0.1f, 5.0f, 15.0f);
                    break;
                        case 1: // Tensione massima (spegnimento) (12.0-24.0V, step 0.1V)
            _config_value = constrain(_config_value + 0.1f, 12.0f, 24.0f);
                    break;
                case 2: // Corrente massima (1.0-20.0A, step 0.1A)
                    _config_value = constrain(_config_value + 0.1f, 1.0f, 20.0f);
                    break;
                case 3: // Capacità (100-10000F, step 100F)
                    _config_value = constrain(_config_value + 100.0f, 100.0f, 10000.0f);
                    break;
            }
            showConfigMenu();
        } else {
            // Naviga tra elementi configurazione
            _config_item = (_config_item + 1) % 4; // 4 elementi: V_min, V_max, I_max, Capacità
            showConfigMenu();
        }
    } else {
        // *** SIMULA COMANDO SERIALE test_display_tasti ***
        LCD_DEBUG_INFO("KEY1 - SIMULA COMANDO test_display_tasti");
        extern String simulatedCommand; // Riferimento alla variabile globale
        simulatedCommand = "test_display_tasti";
        // Il main loop rileverà il comando simulato e lo eseguirà
        return;
    }
}

void LCDDisplay::showConfigMenu() {
    lcd.clear();
    
    if (!_in_config_mode) {
        lcd.setCursor(0, 0);
        lcd.print("CONFIGURAZIONE");  // 14 caratteri - OK
        lcd.setCursor(0, 1);
        lcd.print("KEY2: Entra");     // 11 caratteri - OK
        return;
    }
    
    // *** FIX BUG 1: CARICA SEMPRE IL VALORE REALE DALLA EEPROM ***
    // Se non siamo in modifica, carica il valore dalla EEPROM
    if (!_config_editing) {
        loadConfigValue();
    }
    
    // Nomi brevi che rispettano i 16 caratteri
    const char* config_names[] = {"V Min", "V Max", "I Max", "Capacita"};
    const char* config_units[] = {"V", "V", "A", "F"};
    const char* config_descriptions[] = {"(riatt)", "(spegn)", "(prot)", "(tot)"};
    
    lcd.setCursor(0, 0);
    lcd.print(config_names[_config_item]);
    lcd.print(" ");
    lcd.print(config_descriptions[_config_item]);
    
    lcd.setCursor(0, 1);
    if (_config_editing) {
        // Mostra solo il valore con istruzioni semplici
        lcd.print(String(_config_value, (_config_item == 3) ? 0 : 1));
        lcd.print(config_units[_config_item]);
        lcd.print(" K1+ K2-"); // K1=incrementa, K2=decrementa
    } else {
        // Mostra valore senza "Ora:"
        if (_config_item == 3) { // Capacità senza decimali
            lcd.print(String((int)_config_value));
        } else {
            lcd.print(String(_config_value, 1));
        }
        lcd.print(config_units[_config_item]);
        lcd.print(" K2=Edit"); // Istruzione per entrare in modifica
    }
}

void LCDDisplay::loadConfigValue() {
    LCD_DEBUG_INFO("=== LOAD CONFIG VALUE ===");
    LCD_DEBUG_INFO("Item da caricare: " + String(_config_item));
    
    // *** TEST STATO EEPROM PRIMA DI TUTTO ***
    bool eeprom_valid = isSupercapConfigured();
    LCD_DEBUG_INFO("EEPROM configurata: " + String(eeprom_valid ? "SI" : "NO"));
    
    // Carica i valori reali dalla configurazione EEPROM
    SupercapConfig storage_config = getSupercapConfigWithDefaults();
    
    LCD_DEBUG_INFO("Valori letti da getSupercapConfigWithDefaults():");
    LCD_DEBUG_INFO("  Min voltage: " + String(storage_config.min_voltage, 3) + "V");
    LCD_DEBUG_INFO("  Max voltage: " + String(storage_config.max_voltage, 3) + "V");
    LCD_DEBUG_INFO("  Max current: " + String(storage_config.max_current, 3) + "A");
    LCD_DEBUG_INFO("  Capacitance: " + String(storage_config.capacitance, 1) + "F");
    
    switch (_config_item) {
        case 0: // Tensione minima (riattivazione)
            _config_value = storage_config.min_voltage;
            LCD_DEBUG_INFO("Caricato V Min da EEPROM: " + String(_config_value, 3) + "V");
            break;
        case 1: // Tensione massima (spegnimento)
            _config_value = storage_config.max_voltage;
            LCD_DEBUG_INFO("Caricato V Max da EEPROM: " + String(_config_value, 3) + "V");
            break;
        case 2: // Corrente massima (protezione)
            _config_value = storage_config.max_current;
            LCD_DEBUG_INFO("Caricato I Max da EEPROM: " + String(_config_value, 3) + "A");
            break;
        case 3: // Capacità totale
            _config_value = storage_config.capacitance;
            LCD_DEBUG_INFO("Caricato Capacità da EEPROM: " + String((int)_config_value) + "F");
            break;
    }
    
    LCD_DEBUG_INFO("Valore finale _config_value: " + String(_config_value, 3));
    LCD_DEBUG_INFO("=========================");
}

void LCDDisplay::saveConfigValue() {
    LCD_DEBUG_INFO("Salvataggio configurazione - Item: " + String(_config_item) + " Valore: " + String(_config_value));
    
    // Carica la configurazione attuale dalla EEPROM
    SupercapConfig storage_config = getSupercapConfigWithDefaults();
    
    // Aggiorna solo il valore modificato
    switch (_config_item) {
        case 0: // V Min (riattivazione)
            storage_config.min_voltage = _config_value;
            LCD_DEBUG_INFO("Nuova V MINIMA (riattivazione): " + String(_config_value, 1) + "V");
            LCD_DEBUG_INFO("Sistema si riaccende sotto " + String(_config_value, 1) + "V");
            break;
        case 1: // V Max (spegnimento)
            storage_config.max_voltage = _config_value;
            LCD_DEBUG_INFO("Nuova V MASSIMA (spegnimento): " + String(_config_value, 1) + "V");
            LCD_DEBUG_INFO("Sistema si spegne sopra " + String(_config_value, 1) + "V");
            break;
        case 2: // I Max (protezione)
            storage_config.max_current = _config_value;
            LCD_DEBUG_INFO("Nuova I MASSIMA (protezione): " + String(_config_value, 1) + "A");
            LCD_DEBUG_INFO("Protezione sovracorrente sopra " + String(_config_value, 1) + "A");
            break;
        case 3: // Capacità totale
            storage_config.capacitance = _config_value;
            LCD_DEBUG_INFO("Nuova CAPACITA totale: " + String((int)_config_value) + "F");
            LCD_DEBUG_INFO("Capacità supercondensatori: " + String((int)_config_value) + "F");
            break;
    }
    
    // Salva la configurazione aggiornata nella EEPROM
    if (saveSupercapConfig(storage_config)) {
        LCD_DEBUG_INFO("✅ CONFIGURAZIONE SALVATA IN EEPROM CON SUCCESSO");
    } else {
        LCD_DEBUG_INFO("❌ ERRORE: Impossibile salvare configurazione in EEPROM");
    }
}

void LCDDisplay::handleKey2Press() {
    LCD_DEBUG_INFO("KEY2 premuto");
    _last_key_press = millis();
    
    if (_in_config_mode) {
        if (_config_editing) {
            // *** FIX BUG 2: DECREMENTA valore in modifica ***
            LCD_DEBUG_INFO("KEY2 - Decremento valore");
            switch (_config_item) {
                case 0: // Tensione minima (riattivazione) (5.0-15.0V, step 0.1V) - ABBASSATO DA 10V
                    _config_value = constrain(_config_value - 0.1f, 5.0f, 15.0f);
                    break;
                        case 1: // Tensione massima (spegnimento) (12.0-24.0V, step 0.1V)
            _config_value = constrain(_config_value - 0.1f, 12.0f, 24.0f);
                    break;
                case 2: // Corrente massima (1.0-20.0A, step 0.1A)
                    _config_value = constrain(_config_value - 0.1f, 1.0f, 20.0f);
                    break;
                case 3: // Capacità (100-10000F, step 100F)
                    _config_value = constrain(_config_value - 100.0f, 100.0f, 10000.0f);
                    break;
            }
            showConfigMenu();
        } else {
            // Entra in modifica elemento selezionato
            LCD_DEBUG_INFO("KEY2 - Entra in modifica parametro");
            loadConfigValue(); // Carica il valore attuale dalla EEPROM
            _config_editing = true;
            showConfigMenu();
        }
    } else {
        // *** SIMULA COMANDO SERIALE test_display_tasti ***
        LCD_DEBUG_INFO("KEY2 - SIMULA COMANDO test_display_tasti");
        extern String simulatedCommand; // Riferimento alla variabile globale
        simulatedCommand = "test_display_tasti";
        // Il main loop rileverà il comando simulato e lo eseguirà
            return;
    }
}

void LCDDisplay::handleKey1LongPress() {
    LCD_DEBUG_INFO("🔥 === KEY1 PRESSIONE LUNGA - INIZIO ===");
    LCD_DEBUG_INFO("Stato attuale:");
    LCD_DEBUG_INFO("  _in_config_mode: " + String(_in_config_mode ? "true" : "false"));
    LCD_DEBUG_INFO("  _config_editing: " + String(_config_editing ? "true" : "false"));
    LCD_DEBUG_INFO("  _current_menu: " + String(_current_menu));
    LCD_DEBUG_INFO("  _config_item: " + String(_config_item));
    LCD_DEBUG_INFO("  _config_value: " + String(_config_value, 3));
    
    _last_key_press = millis();
    
    if (_in_config_mode && _config_editing) {
        LCD_DEBUG_INFO("🎯 CASO 1: In config mode E in editing - SALVA ED ESCI CON REBOOT");
        
        // Conferma e salva il valore, poi esce dalla configurazione
        LCD_DEBUG_INFO("📝 Chiamata saveConfigValue()...");
        saveConfigValue();
        LCD_DEBUG_INFO("✅ saveConfigValue() completata");
        
        LCD_DEBUG_INFO("🔄 Cambio stati:");
        _config_editing = false;
        LCD_DEBUG_INFO("  _config_editing = false");
        _in_config_mode = false;
        LCD_DEBUG_INFO("  _in_config_mode = false");
        _current_menu = 0;
        LCD_DEBUG_INFO("  _current_menu = 0");
        
        // Il sistema ora usa rotazione basata su main loop
        LCD_DEBUG_INFO("🔄 Sistema rotazione basato su main loop attivo");
        
        // Mostra messaggio di salvataggio e reboot
        LCD_DEBUG_INFO("💾 Salvataggio completato - Avvio reboot in 3 secondi");
        
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("SALVATO!");
        lcd.setCursor(0, 1);
        lcd.print("Riavvio in 3s...");
        
        // Attesa di 3 secondi per permettere all'utente di leggere il messaggio
        delay(3000);
        
        LCD_DEBUG_INFO("🔄 REBOOT SISTEMA - Configurazione salvata");
        Serial.println("🔄 REBOOT AUTOMATICO - Configurazione supercap salvata");
        Serial.flush(); // Assicura che tutti i messaggi siano inviati
        
        // Reboot del sistema
        ESP.restart();
        
    } else if (!_in_config_mode) {
        LCD_DEBUG_INFO("🎯 CASO 2: NON in config mode - ENTRA IN CONFIG");
        
        // Menu rapido (come prima)
        _current_menu = 1;
        _in_config_mode = true;
        _config_item = 0;
        _config_editing = false;
        _last_key_press = millis();
        LCD_DEBUG_INFO("✅ Entrato in modalità configurazione rapida");
        showConfigMenu();
    } else {
        LCD_DEBUG_INFO("🎯 CASO 3: In config mode ma NON in editing - NESSUNA AZIONE");
        LCD_DEBUG_INFO("Stato: _in_config_mode=true, _config_editing=false");
    }
    
    LCD_DEBUG_INFO("🔥 === KEY1 PRESSIONE LUNGA - FINE ===");
}

void LCDDisplay::handleKey2LongPress() {
    LCD_DEBUG_INFO("=== KEY2 PRESSIONE LUNGA ===");
    LCD_DEBUG_INFO("Stato attuale:");
    LCD_DEBUG_INFO("  _in_config_mode: " + String(_in_config_mode ? "true" : "false"));
    LCD_DEBUG_INFO("  _config_editing: " + String(_config_editing ? "true" : "false"));
    LCD_DEBUG_INFO("  _current_menu: " + String(_current_menu));
    LCD_DEBUG_INFO("  _config_item: " + String(_config_item));
    
    _last_key_press = millis();
    
    if (_in_config_mode && _config_editing) {
        LCD_DEBUG_INFO("CASO 1: In config mode E in editing - SALVA ED ESCI CON REBOOT");
        
        // Conferma e salva il valore, poi esce dalla configurazione
        saveConfigValue();
        
        LCD_DEBUG_INFO("Dopo saveConfigValue(), cambio stati:");
        _config_editing = false;
        LCD_DEBUG_INFO("  _config_editing = false");
        _in_config_mode = false;
        LCD_DEBUG_INFO("  _in_config_mode = false");
        _current_menu = 0;
        LCD_DEBUG_INFO("  _current_menu = 0");
        
        // Il sistema ora usa rotazione basata su main loop
        Serial.println("Sistema rotazione basato su main loop attivo");
        
        // Mostra messaggio di salvataggio e reboot
        LCD_DEBUG_INFO("💾 Salvataggio completato - Avvio reboot in 3 secondi");
        
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("SALVATO!");
        lcd.setCursor(0, 1);
        lcd.print("Riavvio in 3s...");
        
        // Attesa di 3 secondi per permettere all'utente di leggere il messaggio
        delay(3000);
        
        LCD_DEBUG_INFO("🔄 REBOOT SISTEMA - Configurazione salvata");
        Serial.println("🔄 REBOOT AUTOMATICO - Configurazione supercap salvata");
        Serial.flush(); // Assicura che tutti i messaggi siano inviati
        
        // Reboot del sistema
        ESP.restart();
        
    } else if (_in_config_mode) {
        LCD_DEBUG_INFO("CASO 2: In config mode ma NON in editing - ESCI SENZA SALVARE");
        
        // Esci dalla modalità configurazione senza salvare
        _in_config_mode = false;
        LCD_DEBUG_INFO("  _in_config_mode = false");
        _config_editing = false;
        LCD_DEBUG_INFO("  _config_editing = false");
        _current_menu = 0;
        LCD_DEBUG_INFO("  _current_menu = 0");
        
        // Il sistema ora usa rotazione basata su main loop
        LCD_DEBUG_INFO("Sistema rotazione basato su main loop attivo");
        
        LCD_DEBUG_INFO("Chiamata showCurrentMenu()...");
        showCurrentMenu();
        
        LCD_DEBUG_INFO("✅ USCITA SENZA SALVARE COMPLETATA");
    } else {
        LCD_DEBUG_INFO("CASO 3: NON in config mode - RESET DISPLAY");
        
        // Reset display o azione speciale
        showTemporaryMessage("Display Reset", "", 1000);
        
        LCD_DEBUG_INFO("Reset display completato");
    }
    
    LCD_DEBUG_INFO("=== FINE KEY2 PRESSIONE LUNGA ===");
}

void LCDDisplay::update() {
    // Gestione timeout messaggi temporanei
    if (_showing_temp_message) {
        unsigned long current_time = millis();
        unsigned long elapsed = current_time - _temp_message_start;
        
        // Debug ogni 500ms per tracciare il progresso
        static unsigned long last_debug_time = 0;
        if (current_time - last_debug_time >= 500) {
            LCD_DEBUG_INFO("⏱️ MESSAGGIO TEMPORANEO ATTIVO:");
            LCD_DEBUG_INFO("  Tempo trascorso: " + String(elapsed) + "ms / " + String(_temp_message_duration) + "ms");
            LCD_DEBUG_INFO("  Messaggio: '" + _temp_message_line1 + "' | '" + _temp_message_line2 + "'");
            LCD_DEBUG_INFO("  Timestamp start: " + String(_temp_message_start));
            LCD_DEBUG_INFO("  Timestamp current: " + String(current_time));
            LCD_DEBUG_INFO("  Timeout tra: " + String(_temp_message_duration - elapsed) + "ms");
            last_debug_time = current_time;
        }
        
        if (elapsed >= _temp_message_duration) {
            LCD_DEBUG_INFO("🔥 TIMEOUT MESSAGGIO TEMPORANEO SCADUTO!");
            LCD_DEBUG_INFO("  Elapsed: " + String(elapsed) + "ms >= Duration: " + String(_temp_message_duration) + "ms");
            LCD_DEBUG_INFO("  Ritorno al menu normale...");
            
            _showing_temp_message = false;
            _temp_message_line1 = "";
            _temp_message_line2 = "";
            
            // Torna al menu normale
            if (_in_config_mode) {
                LCD_DEBUG_INFO("  Chiamata showConfigMenu() - ancora in config mode");
                showConfigMenu();
            } else {
                LCD_DEBUG_INFO("  Chiamata showCurrentMenu() - _current_menu = " + String(_current_menu));
                showCurrentMenu();
            }
            
            LCD_DEBUG_INFO("✅ TIMEOUT MESSAGGIO TEMPORANEO COMPLETATO");
        }
        // Se stiamo mostrando un messaggio temporaneo, non fare altro
        return;
    }
    
    // *** CORREZIONE TIMEOUT CONFIGURAZIONE ***
    // Gestione timeout configurazione - SOLO se NON si sta editando un valore
    if (_in_config_mode && !_config_editing) {
        unsigned long timeout_ms = 120000; // 2 minuti per navigare tra parametri
        
        if (millis() - _last_key_press > timeout_ms) {
            LCD_DEBUG_INFO("TIMEOUT configurazione - Uscita automatica dopo 2 minuti di inattività");
            LCD_DEBUG_INFO("Stato: _config_editing = false (solo navigazione)");
        
        _in_config_mode = false;
        _config_editing = false;
        _current_menu = 0;
        
        // Il sistema ora usa rotazione basata su main loop
        LCD_DEBUG_INFO("Sistema rotazione basato su main loop attivo dopo timeout");
        
        showCurrentMenu();
    }
    }
    // *** NESSUN TIMEOUT QUANDO SI STA EDITANDO UN VALORE ***
    // Se _config_editing = true, l'utente può prendersi tutto il tempo che vuole
}

void LCDDisplay::showCurrentMenu() {
    switch (_current_menu) {
        case 0: {
            // Menu principale - prepara per aggiornamento dal main loop
            LCD_DEBUG_INFO("showCurrentMenu() - Case 0: Prepara display per main loop");
            
            // Forza modalità 1 (dati elettrici) 
            _display_mode = 1;
            
            // NON mostrare valori fissi qui - lascia che il main loop aggiorni
            // Il main loop chiamerà updateStatus() con i valori reali dei sensori
            
            // Pulisce il display e mostra un messaggio temporaneo
            lcd.clear();
            lcd.setCursor(0, 0);
            lcd.print("Caricamento...");
            lcd.setCursor(0, 1);
            lcd.print("Dati sensori");
            
            // *** FORZA AGGIORNAMENTO IMMEDIATO ***
            // Imposta un flag per forzare l'aggiornamento nel main loop
            _force_immediate_update = true;
            
            LCD_DEBUG_INFO("Display preparato - Il main loop aggiornerà con valori reali");
            LCD_DEBUG_INFO("Flag _force_immediate_update impostato a TRUE");
            break;
        }
        case 1:
            showConfigMenu();
            break;
        case 2:
            showInfoMenu();
            break;
    }
}

void LCDDisplay::showInfoMenu() {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("SONIC BOOM");       // 10 caratteri - OK
    lcd.setCursor(0, 1);
    lcd.print("v1.0 ESP32-C6");    // 13 caratteri - OK (rimosso il trattino)
}

/**
 * @brief Entra in modalità configurazione isolata (come test_display_tasti)
 * Questa modalità isola completamente il display dal main loop
 */
void LCDDisplay::enterIsolatedConfigMode() {
    Serial.println("\n🖥️ === MODALITÀ CONFIGURAZIONE ISOLATA ===");
    Serial.println("Display isolato dal main loop - Controllo completo tasti");
    Serial.println("Premi 'q' nel terminale per uscire forzatamente");
    Serial.println("==========================================\n");
    
    // Forza modalità configurazione per bloccare aggiornamenti automatici
    _in_config_mode = true;
    _config_item = 0;
    _config_editing = false;
    _current_menu = 1;
    _last_key_press = millis();
    // Il sistema ora usa rotazione basata su main loop
    
    Serial.println("✅ Display isolato - Aggiornamenti automatici DISABILITATI");
    Serial.println("✅ Timer rotazione automatica DISABILITATO");
    Serial.println("\n🎮 COMANDI DISPONIBILI:");
    Serial.println("KEY1 (GPIO5): Navigazione/Incremento");
    Serial.println("KEY2 (GPIO15): Selezione/Decremento");
    Serial.println("KEY1 lunga (5s): Salva e riavvia");
    Serial.println("KEY2 lunga (5s): Salva e riavvia");
    Serial.println("\n📊 MONITORAGGIO:");
    
    // Mostra il menu iniziale
    showConfigMenu();
    
    // Variabili per il controllo tasti isolato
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
    
    // Mostra stato iniziale
    Serial.print("Stato display: MODALITÀ CONFIGURAZIONE ISOLATA");
    Serial.print(" | KEY1: ");
    Serial.print(lastKey1State ? "HIGH (non premuto)" : "LOW (premuto)");
    Serial.print(" | KEY2: ");
    Serial.println(lastKey2State ? "HIGH (non premuto)" : "LOW (premuto)");
    Serial.println();
    
    while (testActive) {
        // Controlla se l'utente vuole uscire dal terminale
        if (Serial.available()) {
            char c = Serial.read();
            if (c == 'q' || c == 'Q') {
                Serial.println("🚪 Uscita forzata da terminale");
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
                    handleKey1LongPress();
                    // Se ha salvato e riavviato, il sistema si riavvia automaticamente
                } else if (pressDuration < 1000) {
                    Serial.println("🟢 KEY1 PRESSIONE BREVE - Chiamata handleKey1Press()");
                    handleKey1Press();
                }
            }
            lastKey1State = currentKey1State;
        }
        
        // Rileva pressione lunga KEY1 in corso
        if (currentKey1State == LOW && key1PressStart > 0 && !key1LongDetected) {
            unsigned long pressDuration = millis() - key1PressStart;
            if (pressDuration >= 5000) { // 5 secondi per pressione lunga IMMEDIATA
                key1LongDetected = true;
                Serial.println("🔥 KEY1 PRESSIONE LUNGA IMMEDIATA! (" + String(pressDuration) + "ms) - SALVATAGGIO");
                handleKey1LongPress(); // CHIAMATA IMMEDIATA - Sistema si riavvia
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
                    handleKey2LongPress();
                    // Se ha salvato e riavviato, il sistema si riavvia automaticamente
                } else if (pressDuration < 1000) {
                    Serial.println("🟢 KEY2 PRESSIONE BREVE - Chiamata handleKey2Press()");
                    handleKey2Press();
                }
            }
            lastKey2State = currentKey2State;
        }
        
        // Rileva pressione lunga KEY2 in corso
        if (currentKey2State == LOW && key2PressStart > 0 && !key2LongDetected) {
            unsigned long pressDuration = millis() - key2PressStart;
            if (pressDuration >= 5000) { // 5 secondi per pressione lunga IMMEDIATA
                key2LongDetected = true;
                Serial.println("🔥 KEY2 PRESSIONE LUNGA IMMEDIATA! (" + String(pressDuration) + "ms) - SALVATAGGIO");
                handleKey2LongPress(); // CHIAMATA IMMEDIATA - Sistema si riavvia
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
        
        // Aggiorna solo la logica interna del display (timeout, messaggi temporanei)
        // NON chiamare updateStatus che interferirebbe
        update();
        
        // Mostra statistiche ogni 10 secondi
        if (millis() - lastStatsTime > 10000) {
            Serial.println("\n📊 === STATISTICHE CONFIGURAZIONE ISOLATA ===");
            Serial.print("Modalità display: CONFIGURAZIONE ISOLATA");
            Serial.print(" | Parametro: ");
            const char* config_names[] = {"V Min", "V Max", "I Max", "Capacita"};
            Serial.print(config_names[_config_item]);
            Serial.print(" | Editing: ");
            Serial.println(_config_editing ? "SI" : "NO");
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
            Serial.print("Tempo configurazione: ");
            Serial.print((millis() - testStartTime) / 1000);
            Serial.println(" secondi");
            Serial.println("===============================================\n");
            lastStatsTime = millis();
        }
        
        delay(10); // Piccolo delay per non sovraccaricare
    }
    
    // Statistiche finali
    Serial.println("\n🏁 === CONFIGURAZIONE ISOLATA COMPLETATA ===");
    Serial.print("Durata configurazione: ");
    Serial.print((millis() - testStartTime) / 1000);
    Serial.println(" secondi");
    Serial.print("KEY1: ");
    Serial.print(key1Count);
    Serial.println(" pressioni totali");
    Serial.print("KEY2: ");
    Serial.print(key2Count);
    Serial.println(" pressioni totali");
    Serial.println("============================================\n");
}