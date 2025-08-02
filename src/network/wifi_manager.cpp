/**
 * wifi_manager.cpp
 * Implementazione del gestore WiFi
 */

#include "wifi_manager.h"
#include "storage_manager.h"
#include "old_manager.h"
#include "web_interface.h"
#include "../utils/debug_utils.h"
#include "../core/config.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <time.h>
#include <esp_wifi.h>

// Configurazione Access Point
const char* AP_SSID_PREFIX = "SonicBoom_";
String AP_SSID = "";
IPAddress AP_IP(192, 168, 4, 1);
// Utilizzo delle variabili esterne definite in web_interface.cpp
extern DNSServer dnsServer;
extern WebServer webServer;

// Flag per modalità dual WiFi
bool dualModeActive = false;
extern bool isPaired;

// Flag per modalità solo AP (volatile, si resetta ad ogni riavvio)
bool apOnlyModeActive = false;

// Flag globale per indicare se AP è in modalità recovery
bool apInRecoveryMode = false;

// Variabili per watchdog e gestione errori WiFi
unsigned long lastReconnectAttempt = 0;
int wifiReconnectAttempts = 0;

/**
 * Inizializza il modulo WiFi
 */
void setupWiFi() {
    // Genera SSID per l'access point usando tutto l'ID lampada invece di solo ultimi 4 caratteri
    String chipId = String((uint32_t)ESP.getEfuseMac(), HEX);
    String lampId = getLampId(); // Ottieni l'ID completo della lampada
    
    // Usa l'ID lampada completo per generare un nome AP univoco
    if (lampId.length() > 0) {
        AP_SSID = String(AP_SSID_PREFIX) + "_" + lampId;
    } else {
        // Fallback all'ID chip completo se l'ID lampada non è disponibile
        AP_SSID = String(AP_SSID_PREFIX) + "_" + chipId;
    }
    
    // Solo log essenziale per l'AP
    DEBUG_INFO_PRINTF(CAT_WIFI, "WiFi: SSID AP generato: %s\n", AP_SSID.c_str());
    
    // All'avvio, la modalità solo AP è sempre disabilitata
    apOnlyModeActive = false;
}

/**
 * Tenta la connessione alla rete WiFi configurata
 * 
 * @return true se connesso, false altrimenti
 */
bool connectToWiFi() {
    // Se siamo in modalità solo AP, non tentare connessione
    if (apOnlyModeActive) {
        WIFI_DEBUG_INFO("WiFi: Modalità solo Access Point attiva, skip connessione client");
        return false;
    }
    
    String ssid, password;
    
    // Verifica se ci sono credenziali salvate
    if (!getWiFiCredentials(ssid, password)) {
        WIFI_DEBUG_WARNING("WiFi: Nessuna credenziale salvata");
        return false;
    }
    
    DEBUG_INFO_PRINTF(CAT_WIFI, "WiFi: Tentativo connessione a %s\n", ssid.c_str());
    
    // Se connesso ad altra rete, disconnetti prima
    if (WiFi.status() == WL_CONNECTED) {
        WiFi.disconnect();
        delay(100);
    }
    
    // Imposta WiFi in modalità AP+STA invece di solo STA
    // per mantenere attivo l'access point
    WiFi.mode(WIFI_AP_STA);
    
    // Assicuriamoci che l'AP sia attivo prima di tentare la connessione
    WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
    WiFi.softAP(AP_SSID.c_str());
    dualModeActive = true;
    
    // Avvia connessione
    WiFi.begin(ssid.c_str(), password.c_str());
    
    // Attendi connessione per max 3 secondi
    unsigned long startAttemptTime = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 3000) {
        Serial.print(".");
        delay(250);
    }
    Serial.println();
    
    // Verifica risultato
    if (WiFi.status() == WL_CONNECTED) {
        Serial.print("WiFi: Connesso! IP: ");
        Serial.println(WiFi.localIP());
        
        // Riavvia l'AP per assicurarsi che sia attivo
        Serial.println("WiFi: Riavvio AP in modalità dual dopo connessione");
        WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
        WiFi.softAP(AP_SSID.c_str());
        dualModeActive = true;
        
        return true;
    } else {
        Serial.println("WiFi: Connessione fallita");
        
        // Anche se la connessione fallisce, assicuriamoci che l'AP sia attivo
        Serial.println("WiFi: Riavvio AP dopo fallimento connessione");
        WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
        WiFi.softAP(AP_SSID.c_str());
        dualModeActive = true;
        
        return false;
    }
}

/**
 * Controlla lo stato della connessione WiFi e riconnette se necessario
 */
void checkWiFiConnection() {
    static bool lastAttemptFailed = false;
    static unsigned long lastErrorShown = 0;
    static unsigned long lastAPCheckTime = 0;
    static unsigned long disconnectionStartTime = 0; // Tempo di inizio disconnessione
    static bool disconnectionWarningShown = false;   // Flag per mostrare avviso una sola volta
    
    // Controllo se siamo già in modalità solo Access Point
    if (apOnlyModeActive) {
        // Se siamo in modalità solo AP, assicuriamoci che l'AP sia attivo
        if (!dualModeActive || millis() - lastAPCheckTime > 30000) { // Controllo ogni 30 secondi
            lastAPCheckTime = millis();
            
            // Controlliamo se ci sono client connessi prima di riavviare l'AP
            if (WiFi.softAPgetStationNum() == 0) {
                Serial.println("WiFi: Modalità solo AP attiva, nessun client connesso, riavvio AP...");
                
                // Impostiamo esplicitamente la modalità WIFI_AP
                WiFi.mode(WIFI_AP);
                startAccessPoint();
            } else {
                Serial.println("WiFi: Modalità solo AP attiva, client connessi (" + String(WiFi.softAPgetStationNum()) + "), skip riavvio AP");
            }
        }
        return;
    }
    
    if (!isWiFiConfigured()) {
        // Se non configurato, assicura che l'AP sia attivo
        if (!dualModeActive || millis() - lastAPCheckTime > 30000) { // Controllo ogni 30 secondi
            lastAPCheckTime = millis();
            
            // Controlliamo se ci sono client connessi prima di riavviare l'AP
            if (WiFi.softAPgetStationNum() == 0) {
                WIFI_DEBUG_INFO("WiFi: Non configurato, nessun client connesso, riavvio AP...");
                startAccessPoint();
            } else {
                WIFI_DEBUG_INFO("WiFi: Non configurato, client connessi (" + String(WiFi.softAPgetStationNum()) + "), skip riavvio AP");
            }
        }
        return;
    }
    
    unsigned long currentMillis = millis();
    
    // Verifica periodicamente che l'AP sia attivo
    if (millis() - lastAPCheckTime > 30000) { // Controllo ogni 30 secondi
        lastAPCheckTime = millis();
        if (!dualModeActive || WiFi.softAPgetStationNum() == 0) {
            WIFI_DEBUG_INFO("WiFi: Controllo AP, nessun client connesso, riavvio per sicurezza...");
            startAccessPoint();
        } else {
            WIFI_DEBUG_INFO("WiFi: Controllo AP, client connessi (" + String(WiFi.softAPgetStationNum()) + "), skip riavvio");
        }
    }
    
    // Verifica se la connessione è attiva
    if (WiFi.status() != WL_CONNECTED) {
        // Se è la prima rilevazione di disconnessione, registra il timestamp
        if (disconnectionStartTime == 0) {
            disconnectionStartTime = currentMillis;
            disconnectionWarningShown = false;
            Serial.println("WiFi: Disconnessione rilevata, inizio monitoraggio tempo offline");
        }
        
        // Controllo basato sul tempo: se rimaniamo disconnessi per più di 30 secondi
        // indipendentemente dal numero di tentativi, passiamo a modalità solo AP
        unsigned long disconnectionTime = currentMillis - disconnectionStartTime;
        
        // Avviso quando siamo a metà del tempo di timeout
        if (!disconnectionWarningShown && disconnectionTime > WIFI_PERMANENT_AP_TIMEOUT/2) { // 15 secondi
            Serial.println("WiFi: ATTENZIONE - Disconnesso da " + String(disconnectionTime/1000) + 
                          " secondi. Passaggio a modalità solo AP tra " + 
                          String((WIFI_PERMANENT_AP_TIMEOUT - disconnectionTime)/1000) + " secondi se non si riconnette");
            disconnectionWarningShown = true;
        }
        
        if (disconnectionTime > WIFI_PERMANENT_AP_TIMEOUT) { // 30 secondi
            Serial.println("WiFi: Disconnesso per più di " + String(WIFI_PERMANENT_AP_TIMEOUT/1000) + 
                          " secondi (" + String(disconnectionTime/1000) + " secondi)");
            Serial.println("WiFi: Passaggio a modalità solo Access Point per timeout");
            switchToAPOnlyMode();
            disconnectionStartTime = 0;
            wifiReconnectAttempts = 0;
            return;
        }
        
        // Tenta riconnessione a intervalli regolari
        if (currentMillis - lastReconnectAttempt > WIFI_RECONNECT_INTERVAL) {
            lastReconnectAttempt = currentMillis;
            wifiReconnectAttempts++;
            
            // Mostra sempre il numero del tentativo e il massimo consentito
            Serial.print("WiFi: Tentativo riconnessione #");
            Serial.print(wifiReconnectAttempts);
            Serial.print("/");
            Serial.println(MAX_RECONNECT_ATTEMPTS);
            
            bool reconnected = connectToWiFi();
            
            if (reconnected) {
                wifiReconnectAttempts = 0;
                disconnectionStartTime = 0; // Reset anche del timer di disconnessione
                disconnectionWarningShown = false;
                Serial.println("WiFi: Riconnessione riuscita");
            } else if (wifiReconnectAttempts >= MAX_RECONNECT_ATTEMPTS) {
                // Dopo MAX_RECONNECT_ATTEMPTS tentativi falliti, passiamo alla modalità solo AP permanente
                Serial.println("WiFi: Raggiunto limite massimo tentativi (" + String(MAX_RECONNECT_ATTEMPTS) + ")");
                Serial.println("WiFi: Passaggio a modalità solo Access Point temporanea per questa sessione");
                switchToAPOnlyMode();
                
                // Reset parametri
                wifiReconnectAttempts = 0;
                disconnectionStartTime = 0;
                lastAttemptFailed = false;
            } else {
                // Messaggio solo sui tentativi - NON chiamo startAccessPoint() qui
                // perché potrebbe reimpostare la modalità dual AP+STA
                Serial.print("WiFi: Connessione fallita. Rimangono ");
                Serial.print(MAX_RECONNECT_ATTEMPTS - wifiReconnectAttempts);
                Serial.println(" tentativi prima della modalità solo AP");
                
                // IMPORTANTE: Non richiamiamo startAccessPoint per evitare che 
                // si resetti in modalità dual AP+STA
            }
        }
    } else {
        // Reset contatore tentativi e timer disconnessione quando connesso
        wifiReconnectAttempts = 0;
        disconnectionStartTime = 0;
        disconnectionWarningShown = false;
    }
}

/**
 * Verifica la connessione Internet tramite ping a server noto
 * 
 * @return true se connesso a Internet, false altrimenti
 */
bool checkInternetConnection() {
    if (WiFi.status() != WL_CONNECTED) {
        return false;
    }
    
    HTTPClient http;
    http.begin("http://www.google.com");
    int httpCode = http.GET();
    http.end();
    
    return (httpCode == HTTP_CODE_OK);
}

// === FUNZIONE PER RESET FORZATO CONTATORE ERRORI AP ===

/**
 * @brief Forza riavvio completo del dispositivo per risolvere problemi AP
 * @details Riavvia l'ESP32 per resettare tutti i contatori e stati
 */
void forceRestartAccessPoint() {
    AP_DEBUG_INFO("FORZATURA RIAVVIO DISPOSITIVO per reset completo");
    AP_DEBUG_INFO("Riavvio in 3 secondi...");
    delay(3000);
    ESP.restart();
}

// === FINE FUNZIONI AGGIUNTIVE ===

/**
 * Avvia l'access point
 */
void startAccessPoint() {
    static uint8_t failedApAttempts = 0;
    static unsigned long lastAttemptTime = 0;
    static bool serverConfigured = false;
    
    // Sistema anti-crash: limita frequenza dei tentativi e implementa backoff esponenziale
    unsigned long now = millis();
    unsigned long timeSinceLastAttempt = now - lastAttemptTime;
    
    // Il delay aumenta esponenzialmente con il numero di tentativi falliti
    unsigned long requiredDelay = failedApAttempts > 0 ? (500 * (1 << (failedApAttempts - 1))) : 0;
    if (timeSinceLastAttempt < requiredDelay && failedApAttempts > 0) {
        Serial.printf("AP: Attesa di %lu ms prima di riprovare (tentativo #%d fallito)\n", 
                     requiredDelay, failedApAttempts);
        delay(50);  // Piccola pausa per non bloccare il loop
        return;
    }
    
    lastAttemptTime = now;
    
    // Reset del contatore dopo un lungo periodo di successo
    if (failedApAttempts > 0 && timeSinceLastAttempt > 60000) {
        AP_DEBUG_INFO("Reset contatore errori dopo periodo stabile");
        failedApAttempts = 0;
    }
    
    // Limitatore sicurezza: se troppi fallimenti, saltiamo l'esecuzione per evitare crash
    if (failedApAttempts >= 5) {
        // *** CORREZIONE BUG: Recovery IMMEDIATO invece di attesa 5 minuti ***
        static unsigned long lastFailureTime = 0;
        static bool recovery_message_shown = false;
        
        if (lastFailureTime == 0) {
            lastFailureTime = millis();
            recovery_message_shown = false;
        }
        
        // *** AUMENTO TIMEOUT PER MEMORIA WIFI: Da 30 secondi a 2 minuti ***
        if (millis() - lastFailureTime > 120000) { // 2 minuti per dare tempo al WiFi di liberare memoria
            AP_DEBUG_INFO("🔄 RECOVERY: Reset contatore errori dopo 2min, nuovo tentativo AP");
            failedApAttempts = 0;
            lastFailureTime = 0;
            recovery_message_shown = false;
            apInRecoveryMode = false; // Esce dalla modalità recovery
            // Continua con l'esecuzione normale
        } else {
            // Mostra messaggio solo una volta per non spammare
            if (!recovery_message_shown) {
                AP_DEBUG_ERROR("🛑 AP: Troppi fallimenti (5+), pausa 2 minuti per recovery memoria WiFi");
                Serial.println("💡 Possibile problema: memoria WiFi insufficiente per buffer RX");
                apInRecoveryMode = true; // Entra in modalità recovery
                recovery_message_shown = true;
            }
            
            // *** BUG FIX: Usa delay più piccolo per non bloccare il loop principale ***
            delay(10); // Invece di 50ms, usa 10ms per non rallentare troppo
            return; // Esce dalla funzione
        }
    }
    
    // Controlliamo se ci sono client connessi
    int connectedClients = 0;
    bool clientiConnessi = false;
    
    // Protezione contro letture fallite del numero di client
    try {
        connectedClients = WiFi.softAPgetStationNum();
        clientiConnessi = (connectedClients > 0);
        
        if (clientiConnessi) {
            AP_DEBUG_INFO("");
            Serial.print(connectedClients);
            Serial.println(" client già connessi, mantengo server web attivo");
        }
    } catch (...) {
        AP_DEBUG_ERROR("Errore durante la lettura del numero di client");
        connectedClients = 0;
        clientiConnessi = false;
    }
    
    // Forza riavvio dell'AP anche se già attivo, risolve problemi con l'AP non visibile
    dualModeActive = false;
    
    // Protezione per operazioni WiFi
    bool apModeSet = false;
    bool apSuccess = false;
    bool dnsSuccess = false;
    
    try {
        // Se siamo in modalità solo AP, forza modalità WiFi_AP
        if (apOnlyModeActive) {
            AP_DEBUG_INFO("In modalità solo Access Point, imposto WiFi.mode(WIFI_AP)");
            WiFi.mode(WIFI_AP);
        } else {
            // Controllo se WiFi già configurato per decidere modalità
            bool isConfigured = isWiFiConfigured();
            
            // Se WiFi configurato, usa modalità dual (AP+STA)
            // altrimenti solo AP
            WiFi.mode(isConfigured ? WIFI_AP_STA : WIFI_AP);
        }
        apModeSet = true;
        
        // Configura AP
        if (WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0))) {
            WIFI_DEBUG_INFO("AP: Configurazione IP riuscita");
        } else {
            AP_DEBUG_ERROR("Errore configurazione IP");
        }
        
        // Se non ci sono client connessi, forza disattivazione e riattivazione dell'AP
        if (!clientiConnessi) {
            // Tentativo di disconnessione sicura
            bool disconnectSuccess = false;
            try {
                disconnectSuccess = WiFi.softAPdisconnect(true);
                if (disconnectSuccess) {
                    AP_DEBUG_INFO("Disconnessione AP precedente riuscita");
                } else {
                    AP_DEBUG_ERROR("Errore disconnessione AP (non critico)");
                }
            } catch (...) {
                AP_DEBUG_INFO("Eccezione durante disconnessione AP (continuo)");
            }
            
            delay(100);
            
            // Tentativo di avvio AP con gestione errori
            try {
                if (!WiFi.softAP(AP_SSID.c_str())) {
                    AP_DEBUG_ERROR("Errore avvio AP, riprovo con delay...");
                    delay(500);
                    if (!WiFi.softAP(AP_SSID.c_str())) {
                        AP_DEBUG_INFO("Secondo tentativo fallito, incremento contatore errori");
                        failedApAttempts++;
                        return;
                    }
                }
                apSuccess = true;
                AP_DEBUG_INFO("Avvio AP riuscito");
            } catch (...) {
                AP_DEBUG_INFO("Eccezione durante avvio AP");
                failedApAttempts++;
                return;
            }
            
            // Avvia DNS server per captive portal se avvio AP è riuscito
            if (apSuccess) {
                try {
                    dnsServer.stop(); // Prima ferma qualsiasi istanza DNS precedente
                    delay(50);
                    dnsServer.start(53, "*", AP_IP);
                    dnsSuccess = true;
                    AP_DEBUG_INFO("Avvio DNS server riuscito");
                } catch (...) {
                    AP_DEBUG_ERROR("Errore avvio DNS server");
                }
            }
            
            // Configura e avvia il server web unificato solo se AP è stato avviato correttamente
            if (apSuccess) {
                // Prima di avviare un nuovo server, ci assicuriamo di chiudere quello esistente
                try {
                    webServer.close();
                    delay(100); // Piccola pausa per consentire la chiusura corretta dei socket
                    AP_DEBUG_INFO("Server web precedente chiuso");
                } catch (...) {
                    AP_DEBUG_ERROR("Errore chiusura server web precedente");
                }
                
                // Gestione sicura della configurazione del server web
                try {
                    AP_DEBUG_INFO("Configurazione server web...");
                    setupManagementServer();
                    serverConfigured = true;
                    AP_DEBUG_INFO("Configurazione server web completata con successo");
                } catch (const std::bad_alloc& e) {
                    AP_DEBUG_ERROR("Errore allocazione memoria nel server web");
                    serverConfigured = false;
                    failedApAttempts++;
                } catch (const std::exception& e) {
                    AP_DEBUG_INFO("Eccezione durante config server web: ");
                    Serial.println(e.what());
                    serverConfigured = false;
                    failedApAttempts++;
                } catch (...) {
                    AP_DEBUG_ERROR("Errore sconosciuto durante config server web");
                    serverConfigured = false;
                    failedApAttempts++;
                }
                
                if (apSuccess && serverConfigured) {
                    Serial.print("AP avviato: ");
                    Serial.println(AP_SSID);
                    Serial.print("IP: ");
                    Serial.println(AP_IP.toString());
                    Serial.println("Server web configurazione/gestione attivo");
                    
                    // Reset del contatore errori se tutto è andato a buon fine
                    failedApAttempts = 0;
                }
            }
        } else {
            // Se ci sono client connessi, riavviamo solo l'AP senza disconnettere
            try {
                if (!WiFi.softAP(AP_SSID.c_str())) {
                    AP_DEBUG_ERROR("Errore riconfigurazione AP con client connessi");
                    failedApAttempts++;
                } else {
                    apSuccess = true;
                    Serial.print("AP riconfigurato (mantenendo client): ");
                    Serial.println(AP_SSID);
                    Serial.print("IP: ");
                    Serial.println(AP_IP.toString());
                    failedApAttempts = 0;
                }
            } catch (...) {
                AP_DEBUG_INFO("Eccezione durante riconfigurazione AP");
                failedApAttempts++;
            }
        }
    } catch (const std::exception& e) {
        AP_DEBUG_INFO("Eccezione durante setup AP: ");
        Serial.println(e.what());
        failedApAttempts++;
    } catch (...) {
        AP_DEBUG_ERROR("Errore sconosciuto durante setup AP");
        failedApAttempts++;
    }
    
    // Aggiornamento stato complessivo
    dualModeActive = (apSuccess && apModeSet);
    
    // Feedback stato finale
    if (apSuccess) {
        AP_DEBUG_INFO("Inizializzazione completata con successo");
    } else {
        AP_DEBUG_INFO("Inizializzazione fallita o parziale");
    }
}

/**
 * Sincronizza l'ora NTP
 * 
 * @return true se sincronizzazione riuscita, false altrimenti
 */
bool syncNTPTime() {
    if (WiFi.status() != WL_CONNECTED) {
        return false;
    }
    
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    
    Serial.print("Attesa sincronizzazione NTP...");
    time_t now = time(nullptr);
    int attempts = 0;
    const int maxAttempts = 5;
    
    while (now < 8 * 3600 * 2 && attempts < maxAttempts) {
        delay(300);
        Serial.print(".");
        now = time(nullptr);
        attempts++;
    }
    Serial.println();
    
    if (attempts >= maxAttempts) {
        Serial.println("Sincronizzazione NTP fallita");
        return false;
    }
    
    struct tm timeinfo;
    gmtime_r(&now, &timeinfo);
    Serial.print("Ora corrente: ");
    Serial.println(asctime(&timeinfo));
    
    return true;
}

/**
 * Riavvia il dispositivo
 */
void resetDevice() {
    Serial.println("Riavvio dispositivo...");
    ESP.restart();
}

/**
 * Passa temporaneamente alla modalità solo Access Point
 */
void switchToAPOnlyMode() {
    Serial.println("WiFi: Passaggio a modalità solo Access Point");
    apOnlyModeActive = true;
    
    WiFi.disconnect();
    WiFi.mode(WIFI_AP);
    
    // Riavvia AP con impostazioni corrette
    startAccessPoint();
}

/**
 * Verifica se il dispositivo è in modalità Access Point
 * @return true se il dispositivo è in modalità AP, false altrimenti
 */
bool isInAPMode() {
    // Verifica se siamo in modalità solo AP o se siamo in modalità duale ma non connessi
    return apOnlyModeActive || 
           (dualModeActive && WiFi.status() != WL_CONNECTED) ||
           WiFi.getMode() == WIFI_AP;
}

/**
 * @brief Refresh intelligente dell'Access Point
 * @details Riavvia l'AP solo se non ci sono client connessi
 * @return true se il refresh è stato eseguito, false se saltato
 */
// Funzione per verificare se AP è in modalità recovery
bool isAPInRecoveryMode() {
    return apInRecoveryMode;
}

bool refreshAccessPoint() {
    WIFI_DEBUG_INFO("🔄 Refresh intelligente Access Point...");
    
    // *** BUG FIX: Evita refresh se AP è in recovery mode ***
    if (isAPInRecoveryMode()) {
        WIFI_DEBUG_INFO("AP: In modalità recovery, SKIP refresh");
        return false;
    }
    
    // Verifica client connessi
    int clientCount = WiFi.softAPgetStationNum();
    if (clientCount > 0) {
        WIFI_DEBUG_INFO("AP: " + String(clientCount) + " client connessi, SKIP refresh");
        return false;
    }
    
    WIFI_DEBUG_INFO("AP: Nessun client connesso, eseguo refresh sicuro");
    
    // Backup memoria
    uint32_t freeHeapBefore = ESP.getFreeHeap();
    WIFI_DEBUG_INFO("Memoria libera prima refresh: " + String(freeHeapBefore) + " bytes");
    
    try {
        // Sequenza di stop sicura
        dnsServer.stop();
        webServer.close();
        delay(300); // Pausa più lunga per stabilità
        
        // Riavvio AP
        startAccessPoint();
        
        // Controllo successo
        uint32_t freeHeapAfter = ESP.getFreeHeap();
        int32_t memoryDelta = (int32_t)freeHeapBefore - (int32_t)freeHeapAfter;
        
        WIFI_DEBUG_INFO("Memoria dopo refresh: " + String(freeHeapAfter) + " bytes (delta: " + String(memoryDelta) + ")");
        
        if (memoryDelta > 5000) {
            WIFI_DEBUG_WARNING("Rilevata perdita memoria significativa nel refresh");
        }
        
        WIFI_DEBUG_INFO("✅ Refresh Access Point completato con successo");
        return true;
        
    } catch (...) {
        WIFI_DEBUG_ERROR("❌ Errore durante refresh Access Point");
        return false;
    }
}

/**
 * @brief Refresh forzato dell'Access Point per stabilità nautica
 * @details Esegue refresh anche con client connessi, per ambiente marino
 * @return true se il refresh è stato eseguito, false se fallito
 */
bool forceRefreshAccessPoint() {
    WIFI_DEBUG_INFO("🚢 REFRESH FORZATO Access Point (ambiente nautico)");
    
    int clientCount = WiFi.softAPgetStationNum();
    if (clientCount > 0) {
        WIFI_DEBUG_INFO("AP: " + String(clientCount) + " client connessi, notifica disconnessione...");
        
        // Notifica client della disconnessione imminente
        try {
            webServer.sendHeader("Content-Type", "text/html; charset=UTF-8");
            webServer.send(200, "text/html; charset=UTF-8", 
                "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>Riavvio AP</title></head>"
                "<body><h2>🚢 Riavvio Access Point</h2>"
                "<p>L'Access Point verrà riavviato tra 5 secondi per stabilità.</p>"
                "<p>Riconnettiti automaticamente alla rete <strong>" + AP_SSID + "</strong></p>"
                "<script>setTimeout(function(){window.location.reload();}, 8000);</script>"
                "</body></html>");
        } catch (...) {
            WIFI_DEBUG_WARNING("Impossibile notificare client");
        }
        
        delay(5000); // Attesa per permettere ai client di leggere
    }
    
    // Backup memoria
    uint32_t freeHeapBefore = ESP.getFreeHeap();
    WIFI_DEBUG_INFO("Memoria libera prima refresh forzato: " + String(freeHeapBefore) + " bytes");
    
    try {
        // Disconnetti tutti i client prima del refresh
        WiFi.softAPdisconnect(true);
        delay(1000);
        
        // Sequenza di stop
        dnsServer.stop();
        webServer.close();
        delay(500); // Pausa più lunga per refresh forzato
        
        // Riavvio completo AP
        startAccessPoint();
        
        // Controllo successo
        uint32_t freeHeapAfter = ESP.getFreeHeap();
        int32_t memoryDelta = (int32_t)freeHeapBefore - (int32_t)freeHeapAfter;
        
        WIFI_DEBUG_INFO("Memoria dopo refresh forzato: " + String(freeHeapAfter) + " bytes (delta: " + String(memoryDelta) + ")");
        
        WIFI_DEBUG_INFO("✅ Refresh forzato Access Point completato");
        return true;
        
    } catch (...) {
        WIFI_DEBUG_ERROR("❌ Errore durante refresh forzato Access Point");
        return false;
    }
}

/**
 * @brief Gestisce il sistema di refresh periodico dell'AP
 * @details Chiamare nel loop principale per gestione automatica
 * @return void
 */
void handleAPRefreshSystem() {
    // *** SISTEMA TEMPORANEAMENTE DISABILITATO PER RISOLVERE LOOP ERRORI WIFI ***
    // PROBLEMA: L'ESP32-C6 sta andando in loop di errori WiFi con i continui refresh
    // ERRORE: "wifi:Expected to init 4 rx buffer, actual is 0" + "AP enable failed!"
    //
    // SOLUZIONE TEMPORANEA: Disabilito completamente il refresh automatico dell'AP
    // per permettere al sistema di funzionare stabilmente senza interruzioni WiFi
    
    static bool warningShown = false;
    if (!warningShown) {
        WIFI_DEBUG_WARNING("🚨 SISTEMA REFRESH AP TEMPORANEAMENTE DISABILITATO");
        WIFI_DEBUG_WARNING("Motivo: Loop errori WiFi ESP32-C6 driver");
        WIFI_DEBUG_WARNING("L'AP rimarrà stabile senza refresh automatici");
        warningShown = true;
    }
    
    // Non eseguire nessun refresh per evitare loop errori
    return;
    
    // Il codice originale rimane commentato per ripristino futuro
    /*
    static unsigned long lastApRefresh = 0;
    static unsigned long lastForcedRefresh = 0;
    static uint8_t apRestartFailCount = 0;
    static bool apRefreshActive = true; // ABILITATO per ambiente nautico
    static unsigned long lastCoolingStart = 0;
    
    unsigned long currentTime = millis();
    
    // Controllo cooling period dopo fallimenti
    if (!apRefreshActive) {
        if (currentTime - lastCoolingStart > AP_COOLING_PERIOD) {
            WIFI_DEBUG_INFO("🔄 Fine periodo cooling - Riabilito refresh AP");
            apRefreshActive = true;
            apRestartFailCount = 0;
        } else {
            return; // Durante cooling period, non fare nulla
        }
    }
    
    // Refresh normale (solo senza client) ogni 2 minuti
    if (currentTime - lastApRefresh > AP_REFRESH_INTERVAL) {
        lastApRefresh = currentTime;
        
        if (apRefreshActive) {
            WIFI_DEBUG_VERBOSE("🔄 Tentativo refresh normale AP...");
            
            bool success = refreshAccessPoint();
            if (!success) {
                WIFI_DEBUG_VERBOSE("Refresh saltato - client connessi");
            } else {
                // Reset fallimenti se refresh riuscito
                apRestartFailCount = 0;
            }
        }
    }
    
    // Refresh forzato ogni 30 minuti per stabilità nautica
    if (currentTime - lastForcedRefresh > AP_FORCED_RESTART) {
        lastForcedRefresh = currentTime;
        
        if (apRefreshActive) {
            WIFI_DEBUG_INFO("🚢 REFRESH FORZATO per stabilità nautica");
            
            bool success = forceRefreshAccessPoint();
            if (success) {
                // Reset fallimenti se refresh forzato riuscito
                apRestartFailCount = 0;
                WIFI_DEBUG_INFO("✅ Refresh forzato completato - stabilità nautica OK");
            } else {
                apRestartFailCount++;
                WIFI_DEBUG_ERROR("❌ Refresh forzato fallito (" + String(apRestartFailCount) + "/" + String(AP_MAX_RESTART_FAILURES) + ")");
                
                // Se troppi fallimenti, entra in cooling
                if (apRestartFailCount >= AP_MAX_RESTART_FAILURES) {
                    WIFI_DEBUG_ERROR("🚨 Troppi fallimenti refresh - Cooling period " + String(AP_COOLING_PERIOD/60000) + " minuti");
                    apRefreshActive = false;
                    lastCoolingStart = currentTime;
                }
            }
        }
    }
    */
}