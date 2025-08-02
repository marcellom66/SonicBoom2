/**
 * @file wifi_manager.h
 * @brief Gestore delle connessioni WiFi per la Lampada WiFi
 * @details Implementa funzionalità per la gestione della connessione WiFi,
 * access point, e modalità di accoppiamento
 */

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>

/**
 * @name Variabili globali WiFi
 * @{
 */
extern const char* AP_SSID_PREFIX;       ///< Prefisso per AP in qualsiasi modalità
extern String AP_SSID;                   ///< Nome AP (generato dinamicamente)
extern IPAddress AP_IP;                  ///< Indirizzo IP dell'access point
extern bool dualModeActive;              ///< Indica se la modalità AP+STA è attiva
extern bool isPaired;                    ///< Flag di accoppiamento completato
extern bool apOnlyModeActive;            ///< Modalità solo AP (non salvata in EEPROM, temporanea)
/** @} */

/**
 * @name Timeout e intervalli WiFi
 * @{
 */
/**
 * @def WIFI_RECONNECT_INTERVAL
 * @brief Intervallo tra tentativi di riconnessione in millisecondi (5 secondi)
 */
#define WIFI_RECONNECT_INTERVAL 5000

/**
 * @def MAX_RECONNECT_ATTEMPTS
 * @brief Numero massimo tentativi consecutivi di riconnessione
 */
#define MAX_RECONNECT_ATTEMPTS 6

/**
 * @def WIFI_PERMANENT_AP_TIMEOUT
 * @brief Timeout per passare a modalità solo AP in millisecondi (30 secondi)
 */
#define WIFI_PERMANENT_AP_TIMEOUT 30000
/** @} */

/**
 * @enum BootMode
 * @brief Enumerazione delle possibili modalità di avvio del dispositivo
 */
enum BootMode {
    NORMAL_BOOT,                ///< Avvio normale del dispositivo
    PAIRING_MODE,               ///< Modalità di accoppiamento con altra lampada
    FACTORY_RESET               ///< Ripristino impostazioni di fabbrica
};

/**
 * @brief Inizializza il modulo WiFi
 * @return void
 */
void setupWiFi();

/**
 * @name Funzioni per la gestione della connessione
 * @{
 */
/**
 * @brief Tenta di connettersi alla rete WiFi configurata
 * @return true se la connessione è stata stabilita, false altrimenti
 */
bool connectToWiFi();

/**
 * @brief Verifica lo stato della connessione WiFi e tenta di riconnettersi se necessario
 * @return void
 */
void checkWiFiConnection();

/**
 * @brief Verifica se è presente una connessione a Internet funzionante
 * @return true se la connessione a Internet è attiva, false altrimenti
 */
bool checkInternetConnection();

/**
 * @brief Avvia l'access point con le impostazioni configurate
 * @return void
 */
void startAccessPoint();

/**
 * @brief Passa temporaneamente alla modalità solo Access Point
 * @return void
 */
void switchToAPOnlyMode();

/**
 * @brief Verifica se il dispositivo è in modalità Access Point
 * @return true se il dispositivo è in modalità AP, false altrimenti
 */
bool isInAPMode();

/**
 * @brief Forza riavvio completo del dispositivo per risolvere problemi AP
 * @details Riavvia l'ESP32 per resettare tutti i contatori e stati
 */
void forceRestartAccessPoint();

/**
 * @brief Refresh intelligente dell'Access Point
 * @details Riavvia l'AP solo se non ci sono client connessi
 * @return true se il refresh è stato eseguito, false se saltato
 */
bool refreshAccessPoint();

/**
 * @brief Refresh forzato dell'Access Point per stabilità nautica
 * @details Esegue refresh anche con client connessi, per ambiente marino
 * @return true se il refresh è stato eseguito, false se fallito
 */
bool forceRefreshAccessPoint();

/**
 * @brief Gestisce il sistema di refresh periodico dell'AP
 * @details Chiamare nel loop principale per gestione automatica
 * @return void
 */
void handleAPRefreshSystem();

/**
 * @brief Verifica se AP è in modalità recovery
 * @details Utilizzata per evitare refresh quando AP ha fallimenti
 * @return true se AP è in recovery, false altrimenti
 */
bool isAPInRecoveryMode();
/** @} */

/**
 * @brief Sincronizza l'orologio di sistema tramite NTP
 * @return true se la sincronizzazione è riuscita, false altrimenti
 */
bool syncNTPTime();

/**
 * @brief Ripristina il dispositivo alle impostazioni di fabbrica
 * @return void
 */
void resetDevice();

#endif // WIFI_MANAGER_H 