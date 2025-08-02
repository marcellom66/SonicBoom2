/**
 * @file ota_manager.cpp
 * @brief Implementazione del modulo per gli aggiornamenti Over-The-Air
 * @details Utilizza WebServer standard per ESP32-C6 per gestire gli aggiornamenti
 * firmware tramite interfaccia web
 */

#include "ota_manager.h"
#include "../utils/debug_utils.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Update.h>
#include <ESPmDNS.h>
#include <esp_task_wdt.h>
#include <esp_system.h>
#include <esp_timer.h>
// #include <esp_int_wdt.h> // Libreria non disponibile nella configurazione standard

/**
 * @def MIN_OTA_HEAP_SIZE
 * @brief Minimo heap richiesto per iniziare OTA (120 KB)
 */
#define MIN_OTA_HEAP_SIZE 120000

/**
 * @def OTA_STABILITY_BUFFER_SIZE
 * @brief Buffer di stabilità per prevenire frammentazione memoria (64 KB)
 */
#define OTA_STABILITY_BUFFER_SIZE 65536

/**
 * @def OTA_CHUNK_SIZE
 * @brief Dimensione blocco per la scrittura (1 KB)
 */
#define OTA_CHUNK_SIZE 1024

/**
 * @def OTA_BETWEEN_CHUNKS_DELAY_MS
 * @brief Pausa tra blocchi per dare tempo al sistema (25 ms)
 */
#define OTA_BETWEEN_CHUNKS_DELAY_MS 25

// Variabili globali
bool otaEnabled = false;                      ///< Flag per indicare se OTA è abilitato
bool otaInProgress = false;                   ///< Indica se un'operazione OTA è in corso
String otaHostname = "esp32-ota";             ///< Hostname predefinito
WebServer* otaServer = nullptr;               ///< Puntatore al server web sulla porta 8080
uint8_t* otaStabilityBuffer = nullptr;        ///< Buffer per evitare frammentazione
unsigned long otaStartTime = 0;               ///< Per misurare quanto tempo impiega l'OTA

/**
 * @var otaIndex
 * @brief Pagina HTML per l'interfaccia di upload del firmware
 */
const char* otaIndex = 
"<html>"
"<head>"
"<meta name='viewport' content='width=device-width, initial-scale=1.0'>"
"<title>ESP32 OTA Update</title>"
"<style>"
"body { font-family: Arial, sans-serif; margin: 0; padding: 20px; background: #f7f7f7; color: #333; }"
"h1 { color: #0066cc; }"
".container { max-width: 800px; margin: 0 auto; background: white; padding: 20px; border-radius: 8px; box-shadow: 0 2px 10px rgba(0, 0, 0, 0.1); }"
"progress { width: 100%; height: 25px; }"
"#status { margin: 20px 0; padding: 10px; border-radius: 5px; }"
".success { background-color: #d4edda; color: #155724; }"
".error { background-color: #f8d7da; color: #721c24; }"
".info { background-color: #d1ecf1; color: #0c5460; }"
".btn { background-color: #0066cc; color: white; border: none; padding: 10px 15px; border-radius: 5px; cursor: pointer; }"
".btn:hover { background-color: #0056b3; }"
"form { margin-top: 20px; }"
"</style>"
"</head>"
"<body>"
"<div class='container'>"
"<h1>ESP32 Firmware Update</h1>"
"<div id='status' class='info'>Seleziona un file .bin con il firmware per aggiornare il dispositivo.</div>"
"<form method='POST' action='/update' enctype='multipart/form-data' id='uploadForm'>"
"<input type='file' name='update' id='fileInput' accept='.bin'>"
"<button class='btn' type='submit' id='uploadBtn'>Upload</button>"
"</form>"
"<div id='progressContainer' style='display:none; margin-top: 20px;'>"
"<h3>Avanzamento</h3>"
"<progress id='progressBar' value='0' max='100'></progress>"
"<div id='progressInfo'>0%</div>"
"</div>"
"</div>"
"<script>"
"document.getElementById('uploadForm').addEventListener('submit', function(e) {"
"  e.preventDefault();"
"  const fileInput = document.getElementById('fileInput');"
"  const file = fileInput.files[0];"
"  if (!file) {"
"    document.getElementById('status').className = 'error';"
"    document.getElementById('status').textContent = 'Seleziona prima un file';"
"    return;"
"  }"
"  if (!file.name.endsWith('.bin')) {"
"    document.getElementById('status').className = 'error';"
"    document.getElementById('status').textContent = 'Il file deve avere estensione .bin';"
"    return;"
"  }"
"  document.getElementById('progressContainer').style.display = 'block';"
"  document.getElementById('status').className = 'info';"
"  document.getElementById('status').textContent = 'Caricamento in corso...';"
"  document.getElementById('uploadBtn').disabled = true;"
"  const formData = new FormData();"
"  formData.append('update', file);"
"  const xhr = new XMLHttpRequest();"
"  xhr.open('POST', '/update');"
"  xhr.upload.addEventListener('progress', function(event) {"
"    if (event.lengthComputable) {"
"      const percentage = Math.floor((event.loaded / event.total) * 100);"
"      document.getElementById('progressBar').value = percentage;"
"      document.getElementById('progressInfo').textContent = percentage + '%';"
"    }"
"  });"
"  xhr.addEventListener('load', function() {"
"    if (xhr.status === 200) {"
"      document.getElementById('status').className = 'success';"
"      document.getElementById('status').textContent = 'Aggiornamento completato. Il dispositivo si riavvierà...';"
"      setTimeout(function() { window.location.reload(); }, 15000);"
"    } else {"
"      document.getElementById('status').className = 'error';"
"      document.getElementById('status').textContent = 'Errore durante l\\'aggiornamento: ' + xhr.responseText;"
"      document.getElementById('uploadBtn').disabled = false;"
"    }"
"  });"
"  xhr.addEventListener('error', function() {"
"    document.getElementById('status').className = 'error';"
"    document.getElementById('status').textContent = 'Errore di connessione';"
"    document.getElementById('uploadBtn').disabled = false;"
"  });"
"  xhr.addEventListener('abort', function() {"
"    document.getElementById('status').className = 'error';"
"    document.getElementById('status').textContent = 'Caricamento annullato';"
"    document.getElementById('uploadBtn').disabled = false;"
"  });"
"  xhr.send(formData);"
"});"
"</script>"
"</body>"
"</html>";

/**
 * @brief Inizializza il modulo OTA con hostname specificato
 * 
 * @param hostname Nome host per identificare il dispositivo in rete
 * @return void
 */
void setupOTA(const String& hostname) {
    // Assegna l'hostname
    if (hostname != "") {
        otaHostname = hostname;
    }
    
    // Verifica se il server è già stato creato ed eventualmente eliminalo
    if (otaServer != nullptr) {
        otaServer->stop();
        delete otaServer;
        otaServer = nullptr;
    }
    
    // Crea una nuova istanza del server
    otaServer = new WebServer(8080);
    
    if (otaServer != nullptr) {
        // Inizializza il server solo se l'allocazione è riuscita
        configureOTAWebServer();
    }
}

/**
 * @brief Configura il server web per gestire gli aggiornamenti OTA
 * 
 * @return void
 */
void configureOTAWebServer() {
    if (otaServer == nullptr) {
        // Se il server non è inizializzato, esci
        return;
    }
    
    // Pagina principale per l'upload
    otaServer->on("/", HTTP_GET, []() {
        if (otaServer) {
            otaServer->sendHeader("Connection", "close");
            otaServer->send(200, "text/html", otaIndex);
        }
    });

    // Gestione upload firmware
    otaServer->on("/update", HTTP_POST, []() {
        if (otaServer) {
            otaServer->sendHeader("Connection", "close");
            if (Update.hasError()) {
                String errorMsg = "ERRORE: ";
                errorMsg += Update.errorString();
                otaServer->send(500, "text/plain", errorMsg);
            } else {
                otaServer->send(200, "text/plain", "OK");
                delay(500);
                ESP.restart();
            }
        }
    }, []() {
        if (!otaServer) return;
        
        HTTPUpload& upload = otaServer->upload();
        
        // Prima parte dell'upload - pre-allocazione della memoria
        if (upload.status == UPLOAD_FILE_START) {
            // Verifica la correttezza dell'estensione
            if (!upload.filename.endsWith(".bin")) {
                Update.abort();
                return;
            }
            
            // Controlla memoria disponibile
            size_t freeHeap = ESP.getFreeHeap();
            
            if (freeHeap < MIN_OTA_HEAP_SIZE) {
                Update.abort();
                return;
            }
            
            // Pre-allocazione buffer di stabilità
            if (otaStabilityBuffer == nullptr) {
                otaStabilityBuffer = (uint8_t*)malloc(OTA_STABILITY_BUFFER_SIZE);
                if (otaStabilityBuffer == nullptr) {
                    Update.abort();
                    return;
                } else {
                    // Inizializza il buffer per garantire allocazione corretta
                    memset(otaStabilityBuffer, 0, OTA_STABILITY_BUFFER_SIZE);
                }
            }
            
            // Registra tempo di inizio
            otaStartTime = millis();
            otaInProgress = true;
            
            // Disabilita il task watchdog durante OTA
            // Prima proviamo a deregistrare il task corrente dal watchdog
            // per evitare il problema "task not found"
            esp_task_wdt_delete(NULL);
            
            // Ora possiamo reinizializzare con un timeout più lungo
            // Solo se l'inizializzazione fallisce, procediamo
            esp_err_t wdt_err = esp_task_wdt_deinit();
            if (wdt_err == ESP_OK || wdt_err == ESP_ERR_NOT_FOUND) {
                // Nuova configurazione con timeout esteso
                esp_task_wdt_config_t twdt_config = {
                    .timeout_ms = 180000,   // 3 minuti in millisecondi
                    .idle_core_mask = 0,    // No idle cores
                    .trigger_panic = false  // Non generare panic
                };
                esp_task_wdt_init(&twdt_config);
            }
            
            // Spazio libero in flash
            size_t freeSpace = ESP.getFreeSketchSpace();
            
            // Inizializza aggiornamento
            if (!Update.begin(freeSpace)) {
                if (otaStabilityBuffer) {
                    free(otaStabilityBuffer);
                    otaStabilityBuffer = nullptr;
                }
                return;
            }
            
            // Configura monitoring progresso
            Update.onProgress([](size_t progress, size_t total) {
                // Rimuoviamo il log di progresso per ottimizzare le prestazioni
            });
        } 
        // Durante l'upload - scrittura controllata a blocchi
        else if (upload.status == UPLOAD_FILE_WRITE) {
            // Scrivi a blocchi controllati
            size_t remaining = upload.currentSize;
            size_t writtenThisLoop = 0;
            uint8_t* data = upload.buf;
            
            // Invece di scrivere a piccoli blocchi, scriviamo in chunk più grandi
            // per ridurre le operazioni di I/O e migliorare le prestazioni
            while (remaining > 0) {
                size_t chunkSize = (remaining > OTA_CHUNK_SIZE * 4) ? OTA_CHUNK_SIZE * 4 : remaining;
                
                if (Update.write(data + writtenThisLoop, chunkSize) != chunkSize) {
                    break;
                }
                
                writtenThisLoop += chunkSize;
                remaining -= chunkSize;
                
                // Reset periodico del watchdog e delay per dare tempo al sistema
                // Solo tra blocchi grandi, non tra ogni piccolo chunk
                if (remaining > 0) {
                    // Solo per blocchi maggiori, facciamo un delay per dare respiro al sistema
                    if (chunkSize >= OTA_CHUNK_SIZE) {
                        // Riduco il delay per velocizzare l'operazione ma mantengo un respiro
                        delay(10);
                    }
                    
                    // Facciamo un yield esplicito per dare tempo agli altri task
                    yield();
                }
            }
        } 
        // Fine dell'upload - finalizzazione
        else if (upload.status == UPLOAD_FILE_END) {
            // Calcola tempo totale OTA
            unsigned long otaDuration = millis() - otaStartTime;
            
            // Log risultato
            DEBUG_INFO_PRINTF(CAT_OTA, "OTA completato in %.1f secondi\n", otaDuration / 1000.0);
            
            // Finalizza l'aggiornamento
            if (Update.end(true)) {
                OTA_DEBUG_INFO("OTA: Update completato con successo");
                
                // Libera il buffer di stabilità
                if (otaStabilityBuffer != nullptr) {
                    free(otaStabilityBuffer);
                    otaStabilityBuffer = nullptr;
                }
                
                // Reset watchdog per assicurarsi che non interferisca col riavvio
                esp_task_wdt_delete(NULL);
                
            } else {
                OTA_DEBUG_ERROR("OTA: Errore nella finalizzazione!");
                
                // Libera il buffer di stabilità
                if (otaStabilityBuffer != nullptr) {
                    free(otaStabilityBuffer);
                    otaStabilityBuffer = nullptr;
                }
            }
            
            otaInProgress = false;
        } 
        // Errore - gestione fallimento
        else if (upload.status == UPLOAD_FILE_ABORTED) {
            Update.abort();
            OTA_DEBUG_WARNING("OTA: Upload annullato");
            
            // Libera il buffer di stabilità
            if (otaStabilityBuffer != nullptr) {
                free(otaStabilityBuffer);
                otaStabilityBuffer = nullptr;
            }
            
            otaInProgress = false;
            
            // Reset watchdog anche in caso di errore
            esp_task_wdt_delete(NULL);
        }
        
        // Gestisci il watchdog
        esp_task_wdt_reset();
    });

    // MODIFICA: Rimuovo la limitazione WiFi - Il server OTA deve funzionare anche in modalità AP
    // Il server verrà avviato dalla funzione enableOTA() quando necessario
}

/**
 * @brief Abilita la modalità OTA, avviando il server web sulla porta 8080
 * 
 * @return void
 */
void enableOTA() {
    if (!otaEnabled) {
        // Verifica che il server sia stato creato
        if (otaServer == nullptr) {
            otaServer = new WebServer(8080);
            if (otaServer == nullptr) {
                return; // Impossibile allocare il server
            }
            configureOTAWebServer();
        }
        
        // Imposta hostname per mDNS solo se siamo connessi a WiFi
        if (WiFi.status() == WL_CONNECTED) {
            if (MDNS.begin(otaHostname.c_str())) {
                MDNS.addService("http", "tcp", 8080);
            }
        }
        
        // MODIFICA: Avvia il server web SEMPRE, sia in modalità WiFi che Access Point
        // Il server OTA deve funzionare anche quando siamo in modalità AP
        otaServer->begin();
        OTA_DEBUG_INFO("Server OTA avviato sulla porta 8080");
        
        otaEnabled = true;
    }
}

/**
 * @brief Disabilita la modalità OTA e libera le risorse
 * 
 * @return void
 */
void disableOTA() {
    if (otaEnabled) {
        // Ferma server e mDNS
        if (otaServer != nullptr) {
            otaServer->stop();
        }
        
        MDNS.end();
        
        // Se c'è un buffer di stabilità allocato, liberalo
        if (otaStabilityBuffer) {
            free(otaStabilityBuffer);
            otaStabilityBuffer = nullptr;
        }
        
        otaEnabled = false;
    }
}

/**
 * @brief Verifica se la modalità OTA è attualmente abilitata
 * 
 * @return true se OTA è abilitato, false altrimenti
 */
bool isOTAEnabled() {
    return otaEnabled;
}

/**
 * @brief Gestisce le richieste OTA, da chiamare nel loop principale
 * 
 * @return void
 */
void handleOTA() {
    if (otaEnabled && otaServer != nullptr) {
        otaServer->handleClient();
    }
}

/**
 * @brief Verifica se un'operazione di aggiornamento OTA è in corso
 * 
 * @return true se un aggiornamento è in corso, false altrimenti
 */
bool isOTAInProgress() {
    return otaInProgress;
} 