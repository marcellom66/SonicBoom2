/**
 * @file charger_display_ui.cpp
 * @brief Implementazione interfaccia utente per Sistema di Ricarica Supercondensatori
 * @author Marcello Mangione
 * @date 2024
 * 
 * Implementazione completa dell'interfaccia utente con:
 * - Display LCD 20x4 con menu navigabile
 * - Gestione allarmi visivi e sonori
 * - Statistiche di utilizzo avanzate
 * - Configurazione parametri in tempo reale
 * - Interfaccia web JSON per monitoraggio remoto
 */

#include "charger_display_ui.h"
#include <EEPROM.h>
#include <Preferences.h>

// Definizioni caratteri personalizzati per LCD
uint8_t char_battery_empty[8] = {0x0E, 0x1B, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1F};
uint8_t char_battery_half[8] = {0x0E, 0x1B, 0x11, 0x11, 0x1F, 0x1F, 0x1F, 0x1F};
uint8_t char_battery_full[8] = {0x0E, 0x1B, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F, 0x1F};
uint8_t char_solar[8] = {0x15, 0x0E, 0x1F, 0x0E, 0x0E, 0x04, 0x00, 0x00};
uint8_t char_plug[8] = {0x0A, 0x0A, 0x1F, 0x11, 0x11, 0x0E, 0x04, 0x04};
uint8_t char_arrow_up[8] = {0x04, 0x0E, 0x1F, 0x04, 0x04, 0x04, 0x04, 0x00};
uint8_t char_arrow_down[8] = {0x00, 0x04, 0x04, 0x04, 0x04, 0x1F, 0x0E, 0x04};
uint8_t char_thermometer[8] = {0x04, 0x0A, 0x0A, 0x0E, 0x0E, 0x1F, 0x1F, 0x0E};

// === COSTRUTTORE E INIZIALIZZAZIONE ===

ChargerDisplayUI::ChargerDisplayUI(SupercapCharger* charger_ptr, uint8_t lcd_address, 
                                   uint8_t lcd_cols, uint8_t lcd_rows) :
    _charger(charger_ptr),
    _lcd_cols(lcd_cols),
    _lcd_rows(lcd_rows),
    _current_menu(MENU_MAIN_STATUS),
    _last_display_update(0),
    _last_key_check(0),
    _last_auto_scroll(0),
    _last_statistics_update(0),
    _backlight_timeout_start(0),
    _display_needs_update(true),
    _backlight_on(true),
    _showing_temporary_message(false),
    _alarm_active(false),
    _current_alarm(ALARM_NONE),
    _alarm_acknowledged(true),
    _menu_selection(0),
    _config_value(0),
    _in_edit_mode(false)
{
    _lcd = new LiquidCrystal_I2C(lcd_address, lcd_cols, lcd_rows);
    
    // Inizializza configurazione UI con valori default
    _ui_config = UIConfig();
    
    // Inizializza statistiche
    memset(&_statistics, 0, sizeof(UsageStatistics));
}

bool ChargerDisplayUI::begin() {
    // Inizializza display LCD
    _lcd->init();
    _lcd->backlight();
    _lcd->clear();
    
    // Crea caratteri personalizzati
    createCustomCharacters();
    
    // Carica configurazione e statistiche
    loadConfiguration();
    loadStatistics();
    
    // Messaggio di benvenuto
    _lcd->setCursor(0, 0);
    _lcd->print("   SONIC BOOM");
    _lcd->setCursor(0, 1);
    _lcd->print("Sistema di Ricarica");
    _lcd->setCursor(0, 2);
    _lcd->print("Supercondensatori");
    _lcd->setCursor(0, 3);
    _lcd->print("Inizializzazione...");
    
    delay(2000);
    
    _display_needs_update = true;
    _backlight_timeout_start = millis();
    
    Serial.println("Interfaccia utente inizializzata");
    return true;
}

// === AGGIORNAMENTO PRINCIPALE ===

void ChargerDisplayUI::update() {
    unsigned long current_time = millis();
    
    // Gestione timeout retroilluminazione
    if (_ui_config.backlight_auto) {
        handleBacklightTimeout();
    }
    
    // Controlla allarmi attivi
    if (_alarm_active && !_alarm_acknowledged) {
        handleActiveAlarm();
    }
    
    // Aggiornamento display
    if (current_time - _last_display_update >= UI_UPDATE_INTERVAL || _display_needs_update) {
        if (!_showing_temporary_message || current_time >= _temp_message_end) {
            if (_showing_temporary_message) {
                _showing_temporary_message = false;
                _display_needs_update = true;
            }
            updateDisplay();
        }
        _last_display_update = current_time;
        _display_needs_update = false;
    }
    
    // Scorrimento automatico menu (se abilitato)
    if (_ui_config.auto_scroll && !_in_edit_mode && !_alarm_active && 
        current_time - _last_auto_scroll >= (_ui_config.scroll_interval * 1000)) {
        nextMenu();
        _last_auto_scroll = current_time;
    }
    
    // Aggiornamento statistiche (ogni minuto)
    if (current_time - _last_statistics_update >= 60000) {
        updateStatistics();
        _last_statistics_update = current_time;
    }
}

// === GESTIONE PULSANTI ===

void ChargerDisplayUI::handleKey1Press() {
    beep(BEEP_KEY_PRESS);
    backlightOn();
    
    if (_alarm_active && !_alarm_acknowledged) {
        acknowledgeAlarm();
        return;
    }
    
    if (_showing_temporary_message) {
        _showing_temporary_message = false;
        _display_needs_update = true;
        return;
    }
    
    if (_in_edit_mode) {
        incrementValue();
    } else {
        nextMenu();
        // Avvio diagnostica forzata all'ingresso nella schermata DIAGNOSTICS
        if (_current_menu == MENU_DIAGNOSTICS) {
            showTemporaryMessage("Diagnostica avviata", 2000);
            _charger->forceDiagnosticReading();
        }
    }
    
    _display_needs_update = true;
}

void ChargerDisplayUI::handleKey2Press() {
    beep(BEEP_KEY_PRESS);
    backlightOn();
    
    if (_showing_temporary_message) {
        _showing_temporary_message = false;
        _display_needs_update = true;
        return;
    }
    
    if (_in_edit_mode) {
        confirmEdit();
    } else {
        // Azioni specifiche per ogni menu
        switch (_current_menu) {
            case MENU_MAIN_STATUS:
                // Toggle start/stop ricarica
                if (_charger->getStatus().active_source == SOURCE_NONE) {
                    if (_charger->startCharging()) {
                        showTemporaryMessage("Ricarica avviata", 1500);
                        beep(BEEP_SUCCESS);
                    } else {
                        showTemporaryMessage("Errore avvio", 2000);
                        beep(BEEP_ERROR);
                    }
                } else {
                    _charger->stopCharging(false);
                    showTemporaryMessage("Ricarica arrestata", 1500);
                }
                break;
                
            case MENU_CONFIGURATION:
            case MENU_SET_TARGET_VOLTAGE:
            case MENU_SET_CURRENT_LIMIT:
            case MENU_SET_TEMP_LIMIT:
                enterEditMode();
                break;
                
            case MENU_CALIBRATION:
                showTemporaryMessage("Calibrazione avviata", 2000);
                _charger->performSelfTest();
                break;
                
            case MENU_DIAGNOSTICS:
                showTemporaryMessage("Diagnostica avviata", 2000);
                _charger->forceDiagnosticReading();
                break;
                
            case MENU_FACTORY_RESET:
                if (factoryReset()) {
                    showTemporaryMessage("Reset completato", 2000);
                    beep(BEEP_SUCCESS);
                } else {
                    showTemporaryMessage("Reset fallito", 2000);
                    beep(BEEP_ERROR);
                }
                break;
                
            default:
                // Per altri menu, entra in dettaglio
                break;
        }
    }
    
    _display_needs_update = true;
}

void ChargerDisplayUI::handleKey1LongPress() {
    beep(BEEP_SUCCESS);
    backlightOn();
    
    // Menu rapido - vai direttamente a configurazione
    _current_menu = MENU_CONFIGURATION;
    _display_needs_update = true;
}

void ChargerDisplayUI::handleKey2LongPress() {
    beep(BEEP_SUCCESS);
    backlightOn();
    
    // Azione rapida - reset errori
    if (_charger->resetErrors()) {
        showTemporaryMessage("Errori resettati", 1500);
        beep(BEEP_SUCCESS);
    } else {
        showTemporaryMessage("Reset fallito", 2000);
        beep(BEEP_ERROR);
    }
}

// === GESTIONE DISPLAY ===

void ChargerDisplayUI::updateDisplay() {
    if (!_lcd) return;
    
    switch (_current_menu) {
        case MENU_MAIN_STATUS:
            showMainStatus();
            break;
        case MENU_DETAILED_VOLTAGES:
            showDetailedVoltages();
            break;
        case MENU_CURRENT_POWER:
            showCurrentPower();
            break;
        case MENU_TEMPERATURE:
            showTemperature();
            break;
        case MENU_TIMING_PROGRESS:
            showTimingProgress();
            break;
        case MENU_CONFIGURATION:
            showConfiguration();
            break;
        case MENU_SET_TARGET_VOLTAGE:
            showSetTargetVoltage();
            break;
        case MENU_SET_CURRENT_LIMIT:
            showSetCurrentLimit();
            break;
        case MENU_SET_TEMP_LIMIT:
            showSetTempLimit();
            break;
        case MENU_CALIBRATION:
            showCalibration();
            break;
        case MENU_DIAGNOSTICS:
            showDiagnostics();
            break;
        case MENU_STATISTICS:
            showStatistics();
            break;
        case MENU_ALARMS_HISTORY:
            showAlarmsHistory();
            break;
        case MENU_FACTORY_RESET:
            showFactoryReset();
            break;
        default:
            showMainStatus();
            break;
    }
}

void ChargerDisplayUI::showMainStatus() {
    const ChargerStatus& status = _charger->getStatus();
    _lcd->clear();
    
    // Riga 0: Titolo e stato
    _lcd->setCursor(0, 0);
    _lcd->print("SONIC BOOM ");
    
    // Icona stato
    char status_icon = getStatusIcon(status.error == ERROR_NONE);
    _lcd->print(status_icon);
    
    // Percentuale carica
    float charge_percent = _charger->getChargePercentage();
    _lcd->setCursor(13, 0);
    _lcd->print(String(charge_percent, 0) + "%");
    
    // Riga 1: Tensioni principali
    _lcd->setCursor(0, 1);
    _lcd->print("SC:");
    _lcd->print(formatValue(status.supercap_voltage * 1.0189f, "V", 1));  // Calibrazione per allineamento con multimetro
    _lcd->setCursor(9, 1);
    _lcd->print("BAT:");
    _lcd->print(formatValue(status.battery_voltage, "V", 1));
    
    // Riga 2: Corrente e fonte
    _lcd->setCursor(0, 2);
    _lcd->print("I:");
    _lcd->print(formatValue(status.charge_current * 1.0189f, "A", 2));  // Calibrazione per allineamento con multimetro
    
    // Icona fonte attiva
    _lcd->setCursor(10, 2);
    switch (status.active_source) {
        case SOURCE_BATTERY:
            _lcd->write(CHAR_BATTERY_HALF);
            _lcd->print("BATT");
            break;
        case SOURCE_DC_CONV:
            _lcd->write(CHAR_PLUG);
            _lcd->print("DC");
            break;
        case SOURCE_SOLAR:
            _lcd->write(CHAR_SOLAR);
            _lcd->print("SOL");
            break;
        default:
            _lcd->print("OFF");
            break;
    }
    
    // Riga 3: Barra progresso o stato
    if (status.active_source != SOURCE_NONE) {
        showProgressBar(3, charge_percent, 16);
        _lcd->setCursor(17, 3);
        if (status.temperature > 0) {
            _lcd->write(CHAR_THERMOMETER);
            _lcd->print(String(status.temperature, 0));
        }
    } else {
        _lcd->setCursor(0, 3);
        _lcd->print(_charger->getStateDescription());
    }
}

void ChargerDisplayUI::showDetailedVoltages() {
    const ChargerStatus& status = _charger->getStatus();
    const ChargerConfig& config = _charger->getConfig();
    
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("=== TENSIONI ===");
    
    _lcd->setCursor(0, 1);
    _lcd->print("Supercap: ");
    _lcd->print(formatValue(status.supercap_voltage * 1.0189f, "V", 1));  // Calibrazione per allineamento con multimetro
    
    _lcd->setCursor(0, 2);
    _lcd->print("Batteria: ");
    _lcd->print(formatValue(status.battery_voltage, "V", 2));
    
    _lcd->setCursor(0, 3);
    if (status.dcdc_enabled) {
        _lcd->print("DC/DC:    ");
        _lcd->print(formatValue(status.converter_voltage, "V", 1));
    } else {
        _lcd->print("Target:   ");
        _lcd->print(formatValue(config.target_voltage, "V", 1));
    }
}

void ChargerDisplayUI::showCurrentPower() {
    const ChargerStatus& status = _charger->getStatus();
    
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("== CORRENTE/POT ==");
    
    _lcd->setCursor(0, 1);
    _lcd->print("Corrente: ");
    _lcd->print(formatValue(status.charge_current * 1.0189f, "A", 2));  // Calibrazione per allineamento con multimetro
    
    _lcd->setCursor(0, 2);
    _lcd->print("Filtrata: ");
    _lcd->print(formatValue(status.current_filtered * 1.0189f, "A", 2));  // Calibrazione per allineamento con multimetro
    
    _lcd->setCursor(0, 3);
    float power = (status.supercap_voltage * 1.0189f) * (status.charge_current * 1.0189f);  // Calibrazione per allineamento con multimetro
    _lcd->print("Potenza:  ");
    _lcd->print(formatValue(power, "W", 1));
}

void ChargerDisplayUI::showTemperature() {
    const ChargerStatus& status = _charger->getStatus();
    const ChargerConfig& config = _charger->getConfig();
    
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("== TEMPERATURA ==");
    
    _lcd->setCursor(0, 1);
    _lcd->write(CHAR_THERMOMETER);
    _lcd->print(" Attuale: ");
    _lcd->print(formatValue(status.temperature, "C", 1));
    
    _lcd->setCursor(0, 2);
    _lcd->print("Limite Op: ");
    _lcd->print(formatValue(config.max_temperature, "C", 0));
    
    _lcd->setCursor(0, 3);
    _lcd->print("Max Record:");
    _lcd->print(formatValue(_statistics.max_temperature_recorded, "C", 1));
}

void ChargerDisplayUI::showTimingProgress() {
    const ChargerStatus& status = _charger->getStatus();
    
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("=== PROGRESSO ===");
    
    // Tempo stato attuale
    unsigned long elapsed = (millis() - status.state_start_time) / 1000;
    _lcd->setCursor(0, 1);
    _lcd->print("Stato: ");
    _lcd->print(formatTime(elapsed));
    
    // Tempo stimato
    uint32_t time_remaining = _charger->getEstimatedTimeToComplete();
    if (time_remaining > 0) {
        _lcd->setCursor(0, 2);
        _lcd->print("Rimane: ");
        _lcd->print(formatTime(time_remaining));
    } else {
        _lcd->setCursor(0, 2);
        _lcd->print("Completato");
    }
    
    // Percentuale e barra
    float charge_percent = _charger->getChargePercentage();
    _lcd->setCursor(0, 3);
    _lcd->print(String(charge_percent, 1) + "%");
    showProgressBar(3, charge_percent, 12);
}

void ChargerDisplayUI::showConfiguration() {
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("== CONFIGURAZIONE ==");
    
    if (!_in_edit_mode) {
        const char* config_items[] = {
            "Tensione Target",
            "Limite Corrente", 
            "Limite Temp",
            "Retroillum Auto",
            "Beep Abilitato",
            "Scroll Auto"
        };
        
        uint8_t visible_start = (_menu_selection / 3) * 3;
        
        for (uint8_t i = 0; i < 3 && (visible_start + i) < 6; i++) {
            _lcd->setCursor(0, i + 1);
            if (visible_start + i == _menu_selection) {
                _lcd->print("> ");
            } else {
                _lcd->print("  ");
            }
            _lcd->print(config_items[visible_start + i]);
        }
    } else {
        // Modalità modifica
        _lcd->setCursor(0, 1);
        _lcd->print("Modificando...");
        _lcd->setCursor(0, 2);
        _lcd->print("Valore: ");
        _lcd->print(_config_value);
        _lcd->setCursor(0, 3);
        _lcd->print("KEY1:+/- KEY2:OK");
    }
}

void ChargerDisplayUI::showSetTargetVoltage() {
    const ChargerConfig& config = _charger->getConfig();
    
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("= TENSIONE TARGET =");
    
    _lcd->setCursor(0, 1);
    _lcd->print("Attuale: ");
    _lcd->print(formatValue(config.target_voltage, "V", 1));
    
    if (_in_edit_mode) {
        _lcd->setCursor(0, 2);
        _lcd->print("Nuovo:   ");
        _lcd->print(formatValue(_config_value / 10.0f, "V", 1));
        
        _lcd->setCursor(0, 3);
        _lcd->print("KEY1:+/- KEY2:OK");
    } else {
        _lcd->setCursor(0, 2);
        _lcd->print("Range: 5.0-16.0V");
        _lcd->setCursor(0, 3);
        _lcd->print("KEY2: Modifica");
    }
}

void ChargerDisplayUI::showSetCurrentLimit() {
    const ChargerConfig& config = _charger->getConfig();
    
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("= LIMITE CORRENTE =");
    
    _lcd->setCursor(0, 1);
    _lcd->print("Attuale: ");
    _lcd->print(formatValue(config.max_charge_current, "A", 1));
    
    if (_in_edit_mode) {
        _lcd->setCursor(0, 2);
        _lcd->print("Nuovo:   ");
        _lcd->print(formatValue(_config_value / 10.0f, "A", 1));
        
        _lcd->setCursor(0, 3);
        _lcd->print("KEY1:+/- KEY2:OK");
    } else {
        _lcd->setCursor(0, 2);
        _lcd->print("Range: 1.0-25.0A");
        _lcd->setCursor(0, 3);
        _lcd->print("KEY2: Modifica");
    }
}

void ChargerDisplayUI::showSetTempLimit() {
    const ChargerConfig& config = _charger->getConfig();
    
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("= LIMITE TEMP =");
    
    _lcd->setCursor(0, 1);
    _lcd->print("Attuale: ");
    _lcd->print(formatValue(config.max_temperature, "C", 0));
    
    if (_in_edit_mode) {
        _lcd->setCursor(0, 2);
        _lcd->print("Nuovo:   ");
        _lcd->print(formatValue((float)_config_value, "C", 0));
        
        _lcd->setCursor(0, 3);
        _lcd->print("KEY1:+/- KEY2:OK");
    } else {
        _lcd->setCursor(0, 2);
        _lcd->print("Range: 40-90");
        _lcd->write(CHAR_THERMOMETER);
        _lcd->print("C");
        _lcd->setCursor(0, 3);
        _lcd->print("KEY2: Modifica");
    }
}

void ChargerDisplayUI::showCalibration() {
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("== CALIBRAZIONE ==");
    
    _lcd->setCursor(0, 1);  
    _lcd->print("Autodiagnostica");
    _lcd->setCursor(0, 2);
    _lcd->print("sistema completa");
    _lcd->setCursor(0, 3);
    _lcd->print("KEY2: Avvia test");
}

void ChargerDisplayUI::showDiagnostics() {
    const ChargerStatus& status = _charger->getStatus();
    
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("== DIAGNOSTICA ==");
    
    _lcd->setCursor(0, 1);
    _lcd->print("ADC: ");
    _lcd->print(status.supercap_voltage > 0 ? "OK" : "ERR");
    _lcd->print("  MCP: ");
    _lcd->print(status.dcdc_enabled ? "OK" : "?");
    
    _lcd->setCursor(0, 2);
    _lcd->print("Stato: ");
    _lcd->print(_charger->getStateDescription().substring(0, 10));
    
    _lcd->setCursor(0, 3);
    if (status.error != ERROR_NONE) {
        _lcd->print("ERR: ");
        _lcd->print(_charger->getErrorDescription().substring(0, 14));
    } else {
        _lcd->print("Sistema OK");
    }
}

void ChargerDisplayUI::showStatistics() {
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("== STATISTICHE ==");
    
    _lcd->setCursor(0, 1);
    _lcd->print("Cicli: ");
    _lcd->print(_statistics.total_charge_cycles);
    
    _lcd->setCursor(0, 2);
    _lcd->print("Ore op: ");
    _lcd->print(_statistics.total_operation_hours);
    
    _lcd->setCursor(0, 3);
    _lcd->print("kWh: ");
    _lcd->print(String(_statistics.total_energy_transferred, 2));
}

void ChargerDisplayUI::showAlarmsHistory() {
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("=== ALLARMI ===");
    
    if (_statistics.alarm_count == 0) {
        _lcd->setCursor(0, 2);
        _lcd->print("Nessun allarme");
        return;
    }
    
    // Mostra ultimo allarme
    AlarmRecord& last_alarm = _statistics.recent_alarms[0];
    _lcd->setCursor(0, 1);
    _lcd->print("Ultimo:");
    _lcd->setCursor(0, 2);
    _lcd->print(getAlarmDescription(last_alarm.type).substring(0, 20));
    _lcd->setCursor(0, 3);
    _lcd->print("Tot: ");
    _lcd->print(_statistics.alarm_count);
}

void ChargerDisplayUI::showFactoryReset() {
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("== RESET FABBRICA ==");
    
    _lcd->setCursor(0, 1);
    _lcd->print("ATTENZIONE!");
    _lcd->setCursor(0, 2);
    _lcd->print("Reset completo");
    _lcd->setCursor(0, 3);
    _lcd->print("KEY2: Conferma");
}

// === GESTIONE MENU ===

void ChargerDisplayUI::nextMenu() {
    _current_menu = (UIMenuState)((_current_menu + 1) % MENU_TOTAL_COUNT);
    _menu_selection = 0;
}

void ChargerDisplayUI::previousMenu() {
    _current_menu = (UIMenuState)((_current_menu - 1 + MENU_TOTAL_COUNT) % MENU_TOTAL_COUNT);
    _menu_selection = 0;
}

void ChargerDisplayUI::enterEditMode() {
    _in_edit_mode = true;
    
    // Inizializza valore di config basato su menu corrente
    const ChargerConfig& config = _charger->getConfig();
    
    switch (_current_menu) {
        case MENU_SET_TARGET_VOLTAGE:
            _config_value = (uint16_t)(config.target_voltage * 10);
            break;
        case MENU_SET_CURRENT_LIMIT:
            _config_value = (uint16_t)(config.max_charge_current * 10);
            break;
        case MENU_SET_TEMP_LIMIT:
            _config_value = (uint16_t)config.max_temperature;
            break;
        default:
            _config_value = 0;
            break;
    }
    
    beep(BEEP_KEY_PRESS);
}

void ChargerDisplayUI::exitEditMode() {
    _in_edit_mode = false;
    beep(BEEP_KEY_PRESS);
}

void ChargerDisplayUI::incrementValue() {
    switch (_current_menu) {
        case MENU_SET_TARGET_VOLTAGE:
            _config_value = constrain(_config_value + 5, 50, 160); // 0.5V step
            break;
        case MENU_SET_CURRENT_LIMIT:
            _config_value = constrain(_config_value + 10, 10, 250); // 1A step
            break;
        case MENU_SET_TEMP_LIMIT:
            _config_value = constrain(_config_value + 5, 40, 90); // 5°C step
            break;
        case MENU_CONFIGURATION:
            _menu_selection = (_menu_selection + 1) % 6;
            break;
        default:
            break;
    }
}

void ChargerDisplayUI::decrementValue() {
    switch (_current_menu) {
        case MENU_SET_TARGET_VOLTAGE:
            _config_value = constrain(_config_value - 5, 50, 160);
            break;
        case MENU_SET_CURRENT_LIMIT:
            _config_value = constrain(_config_value - 10, 10, 250);
            break;
        case MENU_SET_TEMP_LIMIT:
            _config_value = constrain(_config_value - 5, 40, 90);
            break;
        case MENU_CONFIGURATION:
            _menu_selection = (_menu_selection - 1 + 6) % 6;
            break;
        default:
            break;
    }
}

void ChargerDisplayUI::confirmEdit() {
    // Applica la modifica
    ChargerConfig new_config = _charger->getConfig();
    bool success = false;
    
    switch (_current_menu) {
        case MENU_SET_TARGET_VOLTAGE: {
            float new_voltage = _config_value / 10.0f;
            success = _charger->setTargetVoltage(new_voltage);
            if (success) {
                showTemporaryMessage("Target: " + String(new_voltage, 1) + "V", 1500);
            }
            break;
        }
        
        case MENU_SET_CURRENT_LIMIT: {
            new_config.max_charge_current = _config_value / 10.0f;
            success = _charger->updateConfig(new_config);
            if (success) {
                showTemporaryMessage("Limite I: " + String(new_config.max_charge_current, 1) + "A", 1500);
            }
            break;
        }
        
        case MENU_SET_TEMP_LIMIT: {
            new_config.max_temperature = (float)_config_value;
            success = _charger->updateConfig(new_config);
            if (success) {
                showTemporaryMessage("Limite T: " + String(_config_value) + "°C", 1500);
            }
            break;
        }
        
        default:
            success = true;
            break;
    }
    
    if (success) {
        beep(BEEP_SUCCESS);
        saveConfiguration();
    } else {
        beep(BEEP_ERROR);
        showTemporaryMessage("Errore modifica", 2000);
    }
    
    exitEditMode();
}

// === GESTIONE ALLARMI ===

void ChargerDisplayUI::showAlarm(AlarmType alarm_type, float value) {
    _alarm_active = true;
    _current_alarm = alarm_type;
    _alarm_start_time = millis();
    _alarm_acknowledged = false;
    
    // Aggiungi allo storico
    addAlarmToHistory(alarm_type, value, getAlarmDescription(alarm_type));
    
    // Mostra immediatamente
    _lcd->clear();
    _lcd->setCursor(0, 0);
    _lcd->print("!!! ALLARME !!!");
    
    _lcd->setCursor(0, 1);
    String desc = getAlarmDescription(alarm_type);
    _lcd->print(desc.substring(0, 20));
    
    if (value > 0) {
        _lcd->setCursor(0, 2);
        _lcd->print("Valore: ");
        _lcd->print(String(value, 1));
    }
    
    _lcd->setCursor(0, 3);
    _lcd->print("KEY1: Riconosci");
    
    // Segnale acustico
    beep(BEEP_ALARM);
}

void ChargerDisplayUI::acknowledgeAlarm() {
    _alarm_acknowledged = true;
    beep(BEEP_SUCCESS);
    showTemporaryMessage("Allarme riconosciuto", 1500);
    
    // Se non ci sono altri allarmi attivi, disattiva
    if (_charger->getStatus().error == ERROR_NONE) {
        _alarm_active = false;
    }
}

void ChargerDisplayUI::addAlarmToHistory(AlarmType type, float value, const String& description) {
    // Sposta gli allarmi esistenti
    for (int i = 9; i > 0; i--) {
        _statistics.recent_alarms[i] = _statistics.recent_alarms[i-1];
    }
    
    // Aggiungi nuovo allarme
    _statistics.recent_alarms[0].type = type;
    _statistics.recent_alarms[0].timestamp = millis();
    _statistics.recent_alarms[0].value = value;
    _statistics.recent_alarms[0].description = description;
    _statistics.recent_alarms[0].acknowledged = false;
    
    _statistics.alarm_count++;
    if (_statistics.alarm_count > 10) _statistics.alarm_count = 10;
    
    saveStatistics();
}

String ChargerDisplayUI::getAlarmDescription(AlarmType type) {
    switch (type) {
        case ALARM_OVERCURRENT: return "Sovracorrente";
        case ALARM_OVERVOLTAGE: return "Sovratensione";
        case ALARM_OVERTEMPERATURE: return "Sovratemperatura";
        case ALARM_UNDERVOLTAGE_BATTERY: return "Batteria scarica";
        case ALARM_CHARGING_TIMEOUT: return "Timeout ricarica";
        case ALARM_HARDWARE_FAILURE: return "Errore hardware";
        default: return "Allarme sconosciuto";
    }
}

void ChargerDisplayUI::handleActiveAlarm() {
    // Lampeggio display per allarmi non riconosciuti
    static unsigned long last_blink = 0;
    static bool blink_state = false;
    
    if (millis() - last_blink > ALARM_BLINK_INTERVAL) {
        blink_state = !blink_state;
        if (blink_state) {
            _lcd->noBacklight();
        } else {
            _lcd->backlight();
        }
        last_blink = millis();
    }
}

// === UTILITÀ ===

void ChargerDisplayUI::createCustomCharacters() {
    _lcd->createChar(CHAR_BATTERY_EMPTY, char_battery_empty);
    _lcd->createChar(CHAR_BATTERY_HALF, char_battery_half);
    _lcd->createChar(CHAR_BATTERY_FULL, char_battery_full);
    _lcd->createChar(CHAR_SOLAR, char_solar);
    _lcd->createChar(CHAR_PLUG, char_plug);
    _lcd->createChar(CHAR_ARROW_UP, char_arrow_up);
    _lcd->createChar(CHAR_ARROW_DOWN, char_arrow_down);
    _lcd->createChar(CHAR_THERMOMETER, char_thermometer);
}

void ChargerDisplayUI::showProgressBar(uint8_t row, float percentage, uint8_t width) {
    _lcd->setCursor(20 - width, row);
    
    uint8_t filled_chars = (percentage * width) / 100;
    
    for (uint8_t i = 0; i < width; i++) {
        if (i < filled_chars) {
            _lcd->print("=");
        } else if (i == filled_chars && percentage > (filled_chars * 100.0f / width)) {
            _lcd->print("-");
        } else {
            _lcd->print(" ");
        }
    }
}

String ChargerDisplayUI::formatTime(uint32_t seconds) {
    if (seconds < 60) {
        return String(seconds) + "s";
    } else if (seconds < 3600) {
        return String(seconds / 60) + "m";
    } else {
        uint16_t hours = seconds / 3600;
        uint16_t minutes = (seconds % 3600) / 60;
        return String(hours) + "h" + String(minutes) + "m";
    }
}

String ChargerDisplayUI::formatValue(float value, const String& unit, uint8_t decimals) {
    return String(value, decimals) + unit;
}

char ChargerDisplayUI::getStatusIcon(bool status_ok) {
    return status_ok ? '+' : '!';
}

void ChargerDisplayUI::beep(uint8_t pattern) {
    if (!_ui_config.beep_enabled) return;
    
    // Implementazione dipende dall'hardware disponibile
    // Placeholder per buzzer/speaker
    Serial.println("BEEP pattern: " + String(pattern));
}

void ChargerDisplayUI::backlightOn() {
    if (!_backlight_on) {
        _lcd->backlight();
        _backlight_on = true;
    }
    _backlight_timeout_start = millis();
}

void ChargerDisplayUI::backlightOff() {
    if (_backlight_on) {
        _lcd->noBacklight();
        _backlight_on = false;
    }
}

void ChargerDisplayUI::handleBacklightTimeout() {
    if (_backlight_on && (millis() - _backlight_timeout_start > (_ui_config.backlight_timeout * 1000))) {
        backlightOff();
    }
}

void ChargerDisplayUI::showTemporaryMessage(const String& message, uint16_t duration_ms) {
    _temp_message = message;
    _temp_message_end = millis() + duration_ms;
    _showing_temporary_message = true;
    
    _lcd->clear();
    centerText(message, 1);
    
    _display_needs_update = false; // Evita sovrascrittura immediata
}

void ChargerDisplayUI::centerText(const String& text, uint8_t row) {
    uint8_t start_pos = (text.length() < _lcd_cols) ? (_lcd_cols - text.length()) / 2 : 0;
    _lcd->setCursor(start_pos, row);
    _lcd->print(text.substring(0, _lcd_cols));
}

void ChargerDisplayUI::clearRow(uint8_t row) {
    _lcd->setCursor(0, row);
    for (uint8_t i = 0; i < _lcd_cols; i++) {
        _lcd->print(" ");
    }
}

// === STATISTICHE ===

void ChargerDisplayUI::updateStatistics() {
    const ChargerStatus& status = _charger->getStatus();
    
    // Aggiorna ore di funzionamento
    _statistics.total_operation_hours = millis() / 3600000;
    
    // Aggiorna record massimi
    if (status.charge_current > _statistics.max_current_recorded) {
        _statistics.max_current_recorded = status.charge_current;
    }
    
    if (status.supercap_voltage > _statistics.max_voltage_recorded) {
        _statistics.max_voltage_recorded = status.supercap_voltage;
    }
    
    if (status.temperature > _statistics.max_temperature_recorded) {
        _statistics.max_temperature_recorded = status.temperature;
    }
    
    // Energia trasferita (approssimativa)
    if (status.charge_current > 0.1f) {
        float power_kw = (status.supercap_voltage * status.charge_current) / 1000.0f;
        _statistics.total_energy_transferred += power_kw / 60.0f; // Per minuto
    }
    
    // Salva ogni 10 minuti
    static uint32_t last_save = 0;
    if (millis() - last_save > 600000) {
        saveStatistics();
        last_save = millis();
    }
}

const UsageStatistics& ChargerDisplayUI::getStatistics() const {
    return _statistics;
}

void ChargerDisplayUI::resetStatistics() {
    memset(&_statistics, 0, sizeof(UsageStatistics));
    saveStatistics();
    showTemporaryMessage("Statistiche resettate", 1500);
}

// === PERSISTENZA DATI ===

bool ChargerDisplayUI::saveConfiguration() {
    Preferences prefs;
    prefs.begin("ui_config", false);
    
    prefs.putBool("backlight_auto", _ui_config.backlight_auto);
    prefs.putUChar("backlight_timeout", _ui_config.backlight_timeout);
    prefs.putUChar("contrast", _ui_config.contrast);
    prefs.putBool("beep_enabled", _ui_config.beep_enabled);
    prefs.putUChar("beep_volume", _ui_config.beep_volume);
    prefs.putBool("auto_scroll", _ui_config.auto_scroll);
    prefs.putUChar("scroll_interval", _ui_config.scroll_interval);
    prefs.putBool("show_graphs", _ui_config.show_graphs);
    prefs.putString("language", _ui_config.language);
    
    prefs.end();
    return true;
}

bool ChargerDisplayUI::loadConfiguration() {
    Preferences prefs;
    prefs.begin("ui_config", true);
    
    _ui_config.backlight_auto = prefs.getBool("backlight_auto", true);
    _ui_config.backlight_timeout = prefs.getUChar("backlight_timeout", 30);
    _ui_config.contrast = prefs.getUChar("contrast", 128);
    _ui_config.beep_enabled = prefs.getBool("beep_enabled", true);
    _ui_config.beep_volume = prefs.getUChar("beep_volume", 128);
    _ui_config.auto_scroll = prefs.getBool("auto_scroll", true);
    _ui_config.scroll_interval = prefs.getUChar("scroll_interval", 5);
    _ui_config.show_graphs = prefs.getBool("show_graphs", true);
    _ui_config.language = prefs.getString("language", "IT");
    
    prefs.end();
    return true;
}

void ChargerDisplayUI::saveStatistics() {
    Preferences prefs;
    prefs.begin("statistics", false);
    
    prefs.putUInt("total_cycles", _statistics.total_charge_cycles);
    prefs.putUInt("total_hours", _statistics.total_operation_hours);
    prefs.putUInt("successful", _statistics.successful_charges);
    prefs.putUInt("failed", _statistics.failed_charges);
    prefs.putFloat("total_energy", _statistics.total_energy_transferred);
    prefs.putFloat("max_current", _statistics.max_current_recorded);
    prefs.putFloat("max_voltage", _statistics.max_voltage_recorded);
    prefs.putFloat("max_temp", _statistics.max_temperature_recorded);
    prefs.putUChar("alarm_count", _statistics.alarm_count);
    
    prefs.end();
}

void ChargerDisplayUI::loadStatistics() {
    Preferences prefs;
    prefs.begin("statistics", true);
    
    _statistics.total_charge_cycles = prefs.getUInt("total_cycles", 0);
    _statistics.total_operation_hours = prefs.getUInt("total_hours", 0);
    _statistics.successful_charges = prefs.getUInt("successful", 0);
    _statistics.failed_charges = prefs.getUInt("failed", 0);
    _statistics.total_energy_transferred = prefs.getFloat("total_energy", 0.0f);
    _statistics.max_current_recorded = prefs.getFloat("max_current", 0.0f);
    _statistics.max_voltage_recorded = prefs.getFloat("max_voltage", 0.0f);
    _statistics.max_temperature_recorded = prefs.getFloat("max_temp", 0.0f);
    _statistics.alarm_count = prefs.getUChar("alarm_count", 0);
    
    prefs.end();
}

bool ChargerDisplayUI::factoryReset() {
    // Reset configurazione
    _ui_config = UIConfig();
    
    // Reset statistiche
    memset(&_statistics, 0, sizeof(UsageStatistics));
    
    // Cancella preferences
    Preferences prefs;
    prefs.begin("ui_config", false);
    prefs.clear();
    prefs.end();
    
    prefs.begin("statistics", false);
    prefs.clear();
    prefs.end();
    
    // Reset sistema di ricarica
    return _charger->resetErrors();
}

// === INTERFACCIA WEB JSON ===

String ChargerDisplayUI::generateWebJSON() {
    DynamicJsonDocument doc(2048);
    
    populateStatusJSON(doc);
    populateConfigJSON(doc);
    populateStatisticsJSON(doc);
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

void ChargerDisplayUI::populateStatusJSON(JsonDocument& doc) {
    const ChargerStatus& status = _charger->getStatus();
    
    JsonObject status_obj = doc.createNestedObject("status");
    status_obj["state"] = _charger->getStateDescription();
    status_obj["supercap_voltage"] = status.supercap_voltage;
    status_obj["battery_voltage"] = status.battery_voltage;
    status_obj["solar_voltage"] = status.solar_voltage;
    status_obj["charge_current"] = status.charge_current;
    status_obj["temperature"] = status.temperature;
    status_obj["efficiency"] = status.efficiency;
    status_obj["charge_percentage"] = _charger->getChargePercentage();
    status_obj["active_source"] = (int)status.active_source;
    status_obj["error"] = _charger->getErrorDescription();
    status_obj["estimated_time"] = _charger->getEstimatedTimeToComplete();
}

void ChargerDisplayUI::populateConfigJSON(JsonDocument& doc) {
    const ChargerConfig& config = _charger->getConfig();
    
    JsonObject config_obj = doc.createNestedObject("config");
    config_obj["target_voltage"] = config.target_voltage;
    config_obj["max_current"] = config.max_charge_current;
    config_obj["max_temperature"] = config.max_temperature;
    config_obj["backlight_auto"] = _ui_config.backlight_auto;
    config_obj["beep_enabled"] = _ui_config.beep_enabled;
    config_obj["auto_scroll"] = _ui_config.auto_scroll;
}

void ChargerDisplayUI::populateStatisticsJSON(JsonDocument& doc) {
    JsonObject stats_obj = doc.createNestedObject("statistics");
    stats_obj["total_cycles"] = _statistics.total_charge_cycles;
    stats_obj["total_hours"] = _statistics.total_operation_hours;
    stats_obj["total_energy"] = _statistics.total_energy_transferred;
    stats_obj["max_current"] = _statistics.max_current_recorded;
    stats_obj["max_voltage"] = _statistics.max_voltage_recorded;
    stats_obj["max_temperature"] = _statistics.max_temperature_recorded;
    stats_obj["alarm_count"] = _statistics.alarm_count;
}

String ChargerDisplayUI::processWebCommand(const String& json_command) {
    DynamicJsonDocument doc(512);
    deserializeJson(doc, json_command);
    
    String command = doc["command"];
    DynamicJsonDocument response(256);
    
    if (command == "start_charging") {
        bool success = _charger->startCharging();
        response["success"] = success;
        response["message"] = success ? "Ricarica avviata" : "Errore avvio ricarica";
    }
    else if (command == "stop_charging") {
        bool success = _charger->stopCharging(false);
        response["success"] = success;
        response["message"] = "Ricarica arrestata";
    }
    else if (command == "set_target_voltage") {
        float voltage = doc["value"];
        bool success = _charger->setTargetVoltage(voltage);
        response["success"] = success;
        response["message"] = success ? "Tensione target aggiornata" : "Errore impostazione tensione";
    }
    else if (command == "reset_errors") {
        bool success = _charger->resetErrors();
        response["success"] = success;
        response["message"] = success ? "Errori resettati" : "Reset fallito";
    }
    else {
        response["success"] = false;
        response["message"] = "Comando non riconosciuto";
    }
    
    String response_string;
    serializeJson(response, response_string);
    return response_string;
}

void ChargerDisplayUI::forceDisplayUpdate() {
    _display_needs_update = true;
}