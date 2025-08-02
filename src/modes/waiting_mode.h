/**
 * @file waiting_mode.h
 * @brief Gestione della modalità di attesa/risposta per Lampada WiFi
 * @details Implementa un sistema che permette all'utente di segnalare
 * l'attesa di una risposta e ricevere notifiche quando questa avviene
 */

#ifndef WAITING_MODE_H
#define WAITING_MODE_H

#include <Arduino.h>
// #include <PubSubClient.h>
// #include "mqtt_handler.h"

/**
 * @enum WaitingState
 * @brief Stati possibili della modalità attesa
 */
enum WaitingState {
  WAITING_OFF,           ///< Modalità disattivata
  WAITING_ACTIVE,        ///< Modalità attesa attiva (lampada rossa fissa)
  WAITING_RESPONDED,     ///< Risposta ricevuta (lampada lampeggiante)
};

/**
 * @name Costanti per la modalità attesa/risposta
 * @{
 */
/**
 * @def WAITING_LONG_PRESS_TIME
 * @brief Tempo di pressione lunga per attivare la modalità attesa (5 secondi)
 */
#define WAITING_LONG_PRESS_TIME 5000

/**
 * @def WAITING_FEEDBACK_TIME
 * @brief Tempo dopo cui iniziare feedback visivo (3.5 secondi)
 */
#define WAITING_FEEDBACK_TIME 3500

/**
 * @def WAITING_BLINK_INTERVAL
 * @brief Intervallo lampeggio in millisecondi
 */
#define WAITING_BLINK_INTERVAL 500
/** @} */

/**
 * @name Variabili di stato della modalità attesa
 * @{
 */
/// Stato corrente della modalità attesa
extern WaitingState currentWaitingState;

/// Flag che indica se la modalità attesa è attiva
extern bool waitingModeActive;

/// Timestamp dell'inizio della pressione del pulsante
extern unsigned long waitingButtonPressTime;

/// Timestamp dell'ultimo lampeggio
extern unsigned long lastBlinkTime;

/// Indica se un'altra lampada è in attesa di risposta
extern bool otherLampWaiting;

/// ID della lampada in attesa di risposta
extern String waitingLampId;

/// Indica se è possibile disattivare la modalità risposta
extern bool canDisableWaitingMode;

/// Timestamp di inizio della modalità risposta
extern unsigned long responseModeStartTime;
/** @} */

/**
 * @def RESPONSE_GRACE_PERIOD
 * @brief Periodo di grazia in millisecondi prima di poter disattivare la modalità risposta (3 secondi)
 */
#define RESPONSE_GRACE_PERIOD 3000

/**
 * @name Funzioni per gestione della modalità attesa
 * @{
 */
/**
 * @brief Inizializza la modalità attesa
 * @return void
 */
void setupWaitingMode();

/**
 * @brief Controlla lo stato del pulsante per la modalità attesa
 * @param buttonPressed True se il pulsante è premuto, false altrimenti
 * @return void
 */
void checkWaitingModeButton(bool buttonPressed);

/**
 * @brief Elabora la logica della modalità attesa
 * @param buttonPressed True se il pulsante è premuto, false altrimenti
 * @return void
 */
void processWaitingMode(bool buttonPressed);

/**
 * @brief Attiva la modalità attesa
 * @return void
 */
void activateWaitingMode();

/**
 * @brief Disattiva la modalità attesa
 * @param triggeredLocally True se la disattivazione è stata richiesta localmente, false se da remoto
 * @return void
 */
void deactivateWaitingMode(bool triggeredLocally);

/**
 * @brief Gestisce la risposta alla modalità attesa
 * @return void
 */
void handleWaitingModeResponse();

/**
 * @brief Aggiorna l'effetto di lampeggio della modalità attesa
 * @return void
 */
void updateWaitingModeBlink();

/**
 * @brief Verifica se la lampada è in modalità attesa
 * @return true se la lampada è in modalità attesa, false altrimenti
 */
bool isInWaitingMode();

/**
 * @brief Invia una risposta a un'altra lampada in attesa
 * @return void
 */
void sendWaitingModeResponse();
/** @} */

/**
 * @name Funzioni per comunicazione (precedentemente MQTT)
 * @{
 */
/**
 * @brief Notifica lo stato della modalità attesa alle altre lampade
 * @param state Carattere che rappresenta lo stato ('A' = attiva, 'O' = disattivata)
 * @return void
 */
void notifyWaitingModeState(char state);

/**
 * @brief Gestisce un messaggio ricevuto relativo alla modalità attesa
 * @param lampId ID della lampada che ha inviato il messaggio
 * @param status Stato della lampada mittente ('A' = attiva, 'O' = disattivata, 'R' = risposta)
 * @return void
 */
void handleWaitingModeMessage(String lampId, char status);
/** @} */

// Referenza all'oggetto client MQTT
// extern PubSubClient mqttClient;

#endif // WAITING_MODE_H 