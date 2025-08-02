/**
 * @file old_manager.h
 * @brief File consolidato per funzionalità legacy
 * @details Mantiene le funzionalità essenziali da led_controller, lovers_mode 
 * e mqtt_handler per mantenere la compatibilità con il resto del codice.
 * Questo modulo aggrega le funzionalità precedentemente separate.
 */

#ifndef OLD_MANAGER_H
#define OLD_MANAGER_H

#include <Arduino.h>

/**
 * @name LED CONTROLLER
 * @brief Sezione che gestisce il controllo dei LED
 * @{
 */
/// Stato corrente della lampada (logico, non fisico)
extern bool lampState;

/// Indica se lo stato è stato cambiato da comando remoto
extern bool isRemoteOn;

/// Indica se la lampada è in modalità risposta
extern bool isInResponseMode;

/// Flag per indicare se notificare il cambio di stato
extern bool shouldNotifyStateChange;

/**
 * @brief Inizializza il controller LED
 * @return void
 */
void setupLED();

/**
 * @brief Aggiorna lo stato logico della lampada
 * @param state Nuovo stato (true = accesa, false = spenta)
 * @param notify_mqtt Se true, notifica lo stato via MQTT
 * @return void
 */
void updateLampState(bool state, bool notify_mqtt = true);

/**
 * @brief Imposta la modalità di risposta
 * @param enable True per attivare, false per disattivare
 * @return void
 */
void setResponseMode(bool enable);

/**
 * @brief Imposta il colore RGB della lampada con notifica
 * @param red Valore del canale rosso (0-255)
 * @param green Valore del canale verde (0-255)
 * @param blue Valore del canale blu (0-255)
 * @param notify Se true, notifica il cambio colore
 * @return void
 */
void setRGBColor(int red, int green, int blue, bool notify);

/**
 * @brief Imposta il colore RGB della lampada senza notifica
 * @param red Valore del canale rosso (0-255)
 * @param green Valore del canale verde (0-255)
 * @param blue Valore del canale blu (0-255)
 * @return void
 */
void setRGBColor(int red, int green, int blue);
/** @} */

/**
 * @name MQTT HANDLER
 * @brief Sezione per la gestione delle comunicazioni MQTT
 * @{
 */
/**
 * @enum LoversMode
 * @brief Stati possibili della modalità innamorati
 */
enum LoversMode {
    LOVERS_MODE_OFF,       ///< Modalità innamorati disattivata
    LOVERS_MODE_WAITING,   ///< In attesa di risposta dal partner
    LOVERS_MODE_ACTIVE     ///< Connessione attiva con il partner
};

/**
 * @def MQTT_RECONNECT_INTERVAL
 * @brief Intervallo tra tentativi di riconnessione MQTT in millisecondi (30 secondi)
 */
#define MQTT_RECONNECT_INTERVAL 30000

/// Stato attuale della modalità innamorati
extern LoversMode loversMode;

/**
 * @brief Inizializza il client MQTT
 * @return void
 */
void setupMQTT();

/**
 * @brief Tenta di connettersi al broker MQTT
 * @return true se la connessione è riuscita, false altrimenti
 */
bool connectToMQTT();

/**
 * @brief Aggiorna lo stato della lampada e notifica via MQTT
 * @param state Nuovo stato (true = accesa, false = spenta)
 * @return void
 */
void updateLampStateAndNotify(bool state);

/**
 * @brief Pubblica un messaggio su un topic MQTT
 * @param topic Topic su cui pubblicare
 * @param payload Contenuto del messaggio
 * @param retain Flag per indicare se il messaggio deve essere mantenuto
 * @return true se la pubblicazione è riuscita, false altrimenti
 */
bool publishMessage(const String& topic, const char* payload, bool retain);

/**
 * @brief Pubblica lo stato della modalità attesa
 * @param state Carattere che indica lo stato ('A' = attiva, 'O' = disattivata)
 * @return void
 */
void publishWaitingModeState(char state);

/**
 * @brief Invia un comando di risposta alla lampada accoppiata
 * @param activate True per attivare, false per disattivare
 * @return void
 */
void sendResponseCommand(bool activate);

/**
 * @brief Pubblica lo stato della modalità risposta
 * @param isActive True se attiva, false se disattivata
 * @return void
 */
void publishResponseStatus(bool isActive);

/**
 * @brief Verifica lo stato della modalità innamorati
 * @return void
 */
void checkLoversModeStatus();
/** @} */

/**
 * @name LOVERS MODE
 * @brief Sezione per la gestione della modalità innamorati
 * @{
 */
/**
 * @enum LampState
 * @brief Stati possibili della lampada
 */
enum LampState {
  STATE_NORMAL,          ///< Modalità normale
  STATE_LOVERS_WAITING,  ///< Modalità innamorati - attesa partner
  STATE_LOVERS_ACTIVE,   ///< Modalità innamorati - sincronia attiva
  STATE_LOVERS_RECEIVED  ///< Modalità innamorati - ricevuto segnale
};

/**
 * @def LOVERS_WAITING_TIMEOUT
 * @brief Timeout modalità attesa in millisecondi (1 minuto)
 */
#define LOVERS_WAITING_TIMEOUT 60000

/**
 * @def LOVERS_LONG_PRESS_TIME
 * @brief Tempo pressione lunga per attivare la modalità in millisecondi (7 secondi)
 */
#define LOVERS_LONG_PRESS_TIME 7000

/**
 * @def LOVERS_FEEDBACK_TIME
 * @brief Tempo dopo cui iniziare feedback visivo in millisecondi (4 secondi)
 */
#define LOVERS_FEEDBACK_TIME 4000

/**
 * @def HEARTBEAT_FAST_INTERVAL
 * @brief Intervallo per incremento intensità in millisecondi (20 ms)
 */
#define HEARTBEAT_FAST_INTERVAL 20

/**
 * @def HEARTBEAT_SLOW_INTERVAL
 * @brief Intervallo per decremento intensità in millisecondi (40 ms)
 */
#define HEARTBEAT_SLOW_INTERVAL 40

/**
 * @def HEARTBEAT_PAUSE
 * @brief Pausa tra battiti in millisecondi (300 ms)
 */
#define HEARTBEAT_PAUSE 300

/// Stato corrente della lampada
extern LampState currentLampState;

/// Timestamp di inizio della modalità attesa
extern unsigned long loversWaitingStartTime;

/// Timestamp dell'ultimo cambio di stato
extern unsigned long lastStateChangeTime;

/// Flag per indicare se lo stato della modalità innamorati è cambiato
extern bool loversStateChanged;

/**
 * @brief Inizializza la modalità innamorati
 * @return void
 */
void setupLoversMode();

/**
 * @brief Verifica se la lampada è in modalità innamorati
 * @return true se la lampada è in una delle modalità innamorati, false altrimenti
 */
bool isInLoversMode();

/**
 * @brief Gestisce la pressione del pulsante per la modalità innamorati
 * @return true se la pressione è stata gestita dalla modalità innamorati, false altrimenti
 */
bool handleLoversButtonPress();

/**
 * @brief Imposta lo stato della modalità innamorati
 * @param state Nuovo stato della lampada
 * @return void
 */
void setLoversState(LampState state);

/**
 * @brief Notifica la lampada accoppiata di un cambio di stato
 * @return void
 */
void notifyPairedLamp();

/**
 * @brief Stampa informazioni di debug sulla modalità innamorati
 * @return void
 */
void debugLoversMode();
/** @} */

#endif // OLD_MANAGER_H