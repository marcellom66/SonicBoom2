/**
 * @file supercap_charger_integration.h
 * @brief Integrazione Sistema di Ricarica Supercondensatori nel progetto SonicBoom
 * @author Marcello Mangione
 * @date 2024
 * 
 * Questo file gestisce l'integrazione del sistema di ricarica intelligente
 * nel progetto esistente, mantenendo la compatibilità con il codice attuale
 * e aggiungendo le nuove funzionalità.
 */

#ifndef SUPERCAP_CHARGER_INTEGRATION_H
#define SUPERCAP_CHARGER_INTEGRATION_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "hardware/supercap_charger.h"

/**
 * @brief Variabili globali per il sistema di ricarica
 */
extern SupercapCharger* supercap_charger;
extern bool charging_system_enabled;
extern bool debug_charging;

/**
 * @brief Inizializza il sistema di ricarica integrato
 * @param mcp_manager Puntatore al manager MCP4161
 * @return true se inizializzazione riuscita
 */
bool initializeChargingSystem(MCP4161Manager* mcp_manager);

/**
 * @brief Aggiorna il sistema di ricarica (chiamare nel loop principale)
 */
void updateChargingSystem();

/**
 * @brief Arresto di emergenza del sistema di ricarica
 */
void emergencyStopCharging();

// RIMOSSA: setClientConfiguration - ora si usano solo valori da EEPROM

/**
 * @brief Ottiene lo stato del sistema di ricarica in formato JSON
 * @return String JSON con stato completo
 */
String getChargingStatusJSON();

/**
 * @brief Ottiene informazioni di base sulla ricarica per la dashboard
 * @param doc Documento JSON da popolare
 */
void addChargingInfoToJSON(JsonDocument& doc);

/**
 * @brief Converte lo stato del caricatore in stringa leggibile
 * @param state Stato del caricatore
 * @return String Descrizione dello stato
 */
String chargerStateToString(ChargerState state);

/**
 * @brief Converte la fonte di alimentazione in stringa leggibile
 * @param source Fonte di alimentazione
 * @return String Descrizione della fonte
 */
String powerSourceToString(PowerSource source);

/**
 * @brief Converte l'errore del caricatore in stringa leggibile
 * @param error Errore del caricatore
 * @return String Descrizione dell'errore
 */
String chargerErrorToString(ChargerError error);

/**
 * @brief Ottiene i parametri di configurazione attuali in formato JSON
 * @return String JSON con i parametri
 */
String getConfigParametersJSON();

/**
 * @brief Aggiorna i parametri di configurazione da valori web
 * @param min_voltage Tensione minima (V)
 * @param max_voltage Tensione massima (V) 
 * @param max_current Corrente massima (A)
 * @param capacitance Capacità (F)
 * @return true se aggiornamento riuscito
 */
bool updateConfigParameters(float min_voltage, float max_voltage, float max_current, float capacitance);

#endif // SUPERCAP_CHARGER_INTEGRATION_H 