/**
 * @file web_interface.h
 * @brief Sistema Web Interface Avanzato per Controllo SonicBoom
 * @author Marcello Mangione
 * @date 2024
 * 
 * @details Sistema completo di interfaccia web per controllo remoto e monitoraggio
 *          del sistema SonicBoom tramite browser. Implementa server HTTP embedded
 *          con API REST, dashboard real-time e configurazione avanzata.
 * 
 * @section web_architecture Architettura Web
 * Il sistema web è strutturato su più livelli:
 * - **HTTP Server**: Server web embedded su porta 80 standard
 * - **DNS Server**: Captive portal per configurazione iniziale
 * - **Template Engine**: Sistema di template HTML dinamici  
 * - **API REST**: Endpoint JSON per comunicazione programmatica
 * - **Dashboard**: Interfaccia grafica real-time per monitoraggio
 * - **Configuration**: Pannello configurazione parametri sistema
 * 
 * @section web_features Funzionalità Principali
 * - **Dashboard Real-time**: Monitoraggio continuo tensioni, correnti, temperature
 * - **Controllo Ricarica**: Start/stop processo ricarica con impostazioni custom
 * - **Configurazione Sistema**: Modifica parametri operativi via web
 * - **Diagnostica Avanzata**: Visualizzazione errori, logs, statistiche
 * - **Grafici Storici**: Visualizzazione dati temporali con zoom/pan
 * - **OTA Updates**: Aggiornamento firmware via interfaccia web
 * - **Responsive Design**: Compatibile mobile/tablet/desktop
 * 
 * @section api_endpoints API REST Endpoints
 * - **GET /api/status**: Stato sistema completo (JSON)
 * - **GET /api/sensors**: Dati sensori real-time (JSON)
 * - **POST /api/charger/start**: Avvia processo ricarica
 * - **POST /api/charger/stop**: Ferma processo ricarica
 * - **POST /api/config**: Aggiorna configurazione sistema
 * - **GET /api/history**: Dati storici per grafici
 * - **POST /api/calibrate**: Avvia calibrazione sistema
 * 
 * @section security_features Sistema Sicurezza
 * - **Password Protection**: Accesso protetto per configurazioni critiche
 * - **Session Management**: Gestione sessioni utente con timeout
 * - **CSRF Protection**: Protezione contro attacchi cross-site
 * - **Input Validation**: Validazione rigorosa tutti gli input utente
 * - **Rate Limiting**: Protezione contro attacchi DoS
 * 
 * @section responsive_design Design Responsivo
 * Interfaccia ottimizzata per tutti i dispositivi:
 * - **Desktop**: Layout completo con sidebar e pannelli multipli
 * - **Tablet**: Layout adattivo con navigazione touch-friendly
 * - **Mobile**: Interface compatta con swipe navigation
 * - **Accessibility**: Supporto lettori schermo e navigazione keyboard
 * 
 * @section template_system Sistema Template
 * Template engine leggero per generazione HTML dinamico:
 * - **Placeholder**: Sostituzione variabili {VARIABLE_NAME}
 * - **Conditional**: Rendering condizionale sezioni HTML
 * - **Loops**: Rendering liste dinamiche (sensori, errori, ecc.)
 * - **Caching**: Cache template per ottimizzazione prestazioni
 * 
 * @note Il sistema web è progettato per funzionare anche in ambienti
 *       con connessione limitata o intermittente (ambiente marino)
 * 
 * @warning L'interfaccia web espone controlli critici del sistema -
 *          utilizzare sempre autenticazione in ambienti di produzione
 * 
 * @see wifi_manager.h per gestione connessione WiFi
 * @see ota_manager.h per aggiornamenti firmware via web
 */

#ifndef WEB_INTERFACE_H
#define WEB_INTERFACE_H

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include "old_manager.h"
#include "storage_manager.h"
#include "wifi_manager.h"
// #include "mqtt_handler.h"

/**
 * @name Variabili globali per il server web
 * @{
 */
/// Server per interfaccia Web sulla porta standard HTTP
extern WebServer webServer;

/// Server DNS per la redirezione delle richieste in modalità captive portal
extern DNSServer dnsServer;

/// Nome dell'Access Point ereditato dal modulo WiFi
extern String AP_SSID;
/** @} */

/**
 * @var unifiedPageTemplate
 * @brief Template HTML per la pagina web unificata
 */
extern const char* unifiedPageTemplate;

/**
 * @name Funzioni di inizializzazione e gestione
 * @{
 */
/**
 * @brief Inizializza l'interfaccia web configurando il server
 * @return void
 */
void setupWebInterface();

/**
 * @brief Gestisce le richieste web in arrivo, da chiamare nel loop principale
 * @return void
 */
void handleWebRequests();

/**
 * @brief Elabora il template HTML sostituendo i segnaposto con dati dinamici
 * @return String Pagina HTML completa con dati aggiornati
 */
String processUnifiedTemplate();

/**
 * @brief Costruisce l'HTML per la dashboard con i dati dei sensori
 * @return String Frammento HTML con i dati dei sensori formattati
 */
String buildDashboardHTML();

/**
 * @brief Costruisce l'HTML per le informazioni di debug
 * @return String Frammento HTML con le informazioni di debug
 */
String buildDebugInfoHTML();

/**
 * @brief Costruisce il codice HTML per mostrare informazioni sull'accoppiamento
 * @return String Frammento HTML con informazioni sulla lampada accoppiata
 */
String buildPairedInfoHTML();

/**
 * @brief Costruisce il codice HTML per mostrare informazioni sul gruppo
 * @return String Frammento HTML con informazioni sul gruppo di lampade
 */
String buildGroupInfoHTML();

/**
 * @brief Costruisce il codice HTML per elencare le lampade online
 * @return String Frammento HTML con l'elenco delle lampade online
 */
String buildOnlineLampsListHTML();

/**
 * @brief Ottiene lo stato di accensione del sistema
 * @return bool Stato di accensione (true = acceso, false = spento)
 */
bool getSystemPowerState();
/** @} */

/**
 * @name Funzioni per la gestione del server di amministrazione
 * @{
 */
/**
 * @brief Configura il server per la gestione avanzata del dispositivo
 * @return void
 */
void setupManagementServer();

/**
 * @brief Gestisce le richieste al server di gestione avanzata
 * @return void
 */
void handleWebServerRequests();
/** @} */

#endif // WEB_INTERFACE_H 