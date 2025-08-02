/**
 * @file ota_manager.h
 * @brief Gestione degli aggiornamenti Over-The-Air per la Lampada WiFi
 * @details Implementa funzionalità per aggiornamenti firmware via web
 * utilizzando AsyncElegantOTA per una gestione robusta degli aggiornamenti
 */

#ifndef OTA_MANAGER_H
#define OTA_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <ESPmDNS.h>
#include <esp_task_wdt.h>

/**
 * @def OTA_TIMEOUT
 * @brief Timeout per la modalità OTA in millisecondi (5 minuti)
 */
#define OTA_TIMEOUT 300000

// Variabili esterne
/**
 * @var otaEnabled
 * @brief Indica se la modalità OTA è attiva
 */
extern bool otaEnabled;

/**
 * @var otaInProgress
 * @brief Indica se un'operazione OTA è attualmente in corso
 */
extern bool otaInProgress;

/**
 * @var otaHostname
 * @brief Nome host per l'identificazione in rete
 */
extern String otaHostname;

/**
 * @var otaServer
 * @brief Puntatore al server web per OTA
 */
extern WebServer* otaServer;

/**
 * @brief Inizializza il modulo OTA con un hostname specifico
 * @param hostname Nome host per identificare il dispositivo in rete
 * @return void
 */
void setupOTA(const String& hostname = "");

/**
 * @brief Configura il server web per la gestione degli aggiornamenti OTA
 * @return void
 */
void configureOTAWebServer();

/**
 * @brief Abilita la modalità OTA, avviando il server web su porta 8080
 * @return void
 */
void enableOTA();

/**
 * @brief Disabilita la modalità OTA e libera le risorse
 * @return void
 */
void disableOTA();

/**
 * @brief Gestisce le richieste OTA, da chiamare nel loop principale
 * @return void
 */
void handleOTA();

/**
 * @brief Verifica se la modalità OTA è attualmente abilitata
 * @return true se OTA è abilitato, false altrimenti
 */
bool isOTAEnabled();

/**
 * @brief Verifica se un'operazione di aggiornamento OTA è in corso
 * @return true se un aggiornamento è in corso, false altrimenti
 */
bool isOTAInProgress();

#endif // OTA_MANAGER_H 