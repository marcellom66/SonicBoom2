/**
 * old_manager.cpp
 * File consolidato che mantiene le funzionalità essenziali da led_controller, lovers_mode e mqtt_handler
 * per mantenere la compatibilità con il resto del codice.
 */

#include "old_manager.h"
#include "storage_manager.h"
#include <Arduino.h>

// ===== VARIABILI GLOBALI CONDIVISE =====
// Accediamo alla variabile locallyTurnedOn
extern bool locallyTurnedOn;

// ===== LED CONTROLLER =====
// Stato corrente (mantenuto solo per compatibilità)
bool lampState = false;
bool isRemoteOn = false; // Indica se la lampada è stata accesa da un altro utente
bool isInResponseMode = false; // Indica se siamo in modalità risposta
bool shouldNotifyStateChange = true;
bool originalLampState = false;

// Struttura colore (mantenuta solo per compatibilità)
struct RGBColor {
    int red;
    int green;
    int blue;
} currentColor = {0, 0, 0};

/**
 * Inizializza il controller LED (funzione vuota)
 */
void setupLED() {
    Serial.println("Inizializzazione controller LED disabilitato");
    lampState = false;
}

/**
 * Aggiorna lo stato della lampada (solo logico, senza LED fisici)
 */
void updateLampState(bool state, bool notify_mqtt) {
    bool prevState = lampState;
    lampState = state;
    
    Serial.print("Stato lampada: ");
    Serial.println(state ? "ON" : "OFF");
    
    if (notify_mqtt && prevState != state) {
        Serial.println("Cambio stato registrato");
    }
}

/**
 * Imposta la modalità risposta (solo logica, senza LED fisici)
 */
void setResponseMode(bool enable) {
    if (enable && !isInResponseMode) {
        originalLampState = lampState;
    }
    
    isInResponseMode = enable;
    
    Serial.print("Modalità risposta: ");
    Serial.println(enable ? "ATTIVA" : "DISATTIVA");
    
    if (!enable && isInResponseMode) {
        updateLampState(originalLampState);
    }
}

/**
 * Imposta il colore RGB (funzione vuota)
 * Mantiene solo la logica di stato senza controllare LED fisici
 */
void setRGBColor(int red, int green, int blue, bool notify) {
    currentColor.red = red;
    currentColor.green = green;
    currentColor.blue = blue;
    
    bool newState = (red > 0 || green > 0 || blue > 0);
    
    if (newState != lampState && notify) {
        updateLampState(newState, notify);
    } else {
        lampState = newState;
    }
}

/**
 * Overload per mantenere compatibilità con il codice esistente
 */
void setRGBColor(int red, int green, int blue) {
    setRGBColor(red, green, blue, shouldNotifyStateChange);
}

// ===== MQTT HANDLER =====
// Definizione delle variabili
LoversMode loversMode = LOVERS_MODE_OFF;

/**
 * Inizializza il gestore MQTT (stub vuoto)
 */
void setupMQTT() {
    Serial.println("MQTT disabilitato");
}

/**
 * Tenta la connessione al broker MQTT (stub vuoto)
 */
bool connectToMQTT() {
    return false;
}

/**
 * Aggiorna lo stato della lampada e notifica (stub vuoto)
 */
void updateLampStateAndNotify(bool state) {
    // Non fa nulla, MQTT disabilitato
}

/**
 * Pubblica un messaggio su un topic (stub vuoto)
 */
bool publishMessage(const String& topic, const char* payload, bool retain) {
    return false;
}

/**
 * Pubblica lo stato della modalità attesa (stub vuoto)
 */
void publishWaitingModeState(char state) {
    // Non fa nulla, MQTT disabilitato
}

/**
 * Invia il comando di risposta (stub vuoto)
 */
void sendResponseCommand(bool activate) {
    // Non fa nulla, MQTT disabilitato
}

/**
 * Pubblica lo stato di risposta (stub vuoto)
 */
void publishResponseStatus(bool isActive) {
    // Non fa nulla, MQTT disabilitato
}

/**
 * Controlla lo stato della modalità innamorati (stub vuoto)
 */
void checkLoversModeStatus() {
    // Non fa nulla, MQTT disabilitato
}

// ===== LOVERS MODE =====
// Variabili globali per la gestione della modalità innamorati
LampState currentLampState = STATE_NORMAL;
unsigned long loversWaitingStartTime = 0;
unsigned long lastStateChangeTime = 0;
bool loversStateChanged = false;

/**
 * Inizializza la modalità innamorati
 */
void setupLoversMode() {
    currentLampState = STATE_NORMAL;
    loversWaitingStartTime = 0;
    lastStateChangeTime = 0;
    loversStateChanged = false;
    
    Serial.println("Modalità innamorati inizializzata (disabilitata)");
}

/**
 * Verifica se la lampada è in modalità innamorati (attiva o in attesa)
 */
bool isInLoversMode() {
    return (currentLampState == STATE_LOVERS_WAITING || currentLampState == STATE_LOVERS_ACTIVE);
}

/**
 * Gestisce la pressione del pulsante in modalità innamorati
 */
bool handleLoversButtonPress() {
    return false;
}

/**
 * Imposta lo stato di accoppiamento con un'altra lampada
 */
void setLoversState(LampState state) {
    if (currentLampState != state) {
        currentLampState = state;
        loversStateChanged = true;
        lastStateChangeTime = millis();
        
        if (state == STATE_LOVERS_WAITING) {
            loversWaitingStartTime = millis();
        }
    }
}

/**
 * Debug: stampa informazioni sulla modalità innamorati
 */
void debugLoversMode() {
    Serial.println("\n=== LOVERS MODE STATUS ===");
    Serial.print("Current state: ");
    
    switch (currentLampState) {
        case STATE_NORMAL:
            Serial.println("NORMAL");
            break;
        case STATE_LOVERS_WAITING:
            Serial.println("WAITING");
            break;
        case STATE_LOVERS_ACTIVE:
            Serial.println("ACTIVE");
            break;
        case STATE_LOVERS_RECEIVED:
            Serial.println("RECEIVED");
            break;
        default:
            Serial.println("UNKNOWN");
    }
    
    if (currentLampState == STATE_LOVERS_WAITING) {
        unsigned long waitingTime = (millis() - loversWaitingStartTime) / 1000;
        Serial.print("Waiting for: ");
        Serial.print(waitingTime);
        Serial.println(" seconds");
    }
    
    Serial.println("=======================\n");
}

/**
 * Notifica alla lampada accoppiata che è stato premuto il pulsante
 */
void notifyPairedLamp() {
    // Funzione disabilitata
}