/**
 * waiting_mode.cpp
 * Implementazione della modalità di attesa/risposta per Lampada WiFi
 */

#include "waiting_mode.h"
#include "old_manager.h"
// #include "mqtt_handler.h"
#include <Arduino.h>

// Variabili di stato
WaitingState currentWaitingState = WAITING_OFF;
bool waitingModeActive = false;
unsigned long waitingButtonPressTime = 0;
unsigned long lastBlinkTime = 0;
bool blinkState = false;

// Nuova variabile per tracciare se abbiamo ricevuto un messaggio di attesa da un'altra lampada
bool otherLampWaiting = false;
String waitingLampId = "";  // ID della lampada in attesa

// Variabile per impedire la disattivazione immediata della modalità attesa dopo aver ricevuto una risposta
// Verrà impostata a true solo dopo un certo periodo dalla ricezione della risposta
bool canDisableWaitingMode = false;
unsigned long responseModeStartTime = 0;
#define RESPONSE_GRACE_PERIOD 3000  // Periodo di grazia di 3 secondi prima di poter disattivare

// Dichiarazioni di funzioni esterne
extern String getLampId();
// extern bool publishMessage(const String& topic, const char* payload, bool retain);

/**
 * Inizializza la modalità attesa
 */
void setupWaitingMode() {
    Serial.println("La modalità attesa è stata disabilitata");
}

/**
 * Verifica se il pulsante è stato premuto per attivare la modalità attesa
 */
void checkWaitingModeButton(bool buttonPressed) {
    // Questo è un segnaposto vuoto in quanto la gestione dei pulsanti è stata rimossa
}

/**
 * Gestisce la logica della modalità di attesa
 */
void processWaitingMode(bool buttonPressed) {
    // Questo è un segnaposto vuoto in quanto la modalità attesa è ora disabilitata
}

/**
 * Attiva la modalità attesa
 */
void activateWaitingMode() {
    // Questo è un segnaposto vuoto in quanto la modalità attesa è ora disabilitata
}

/**
 * Disattiva la modalità attesa
 */
void deactivateWaitingMode(bool sendCommand) {
    // Questo è un segnaposto vuoto in quanto la modalità attesa è ora disabilitata
}

/**
 * Attiva la modalità risposta
 */
void handleWaitingModeResponse() {
    if (currentWaitingState == WAITING_ACTIVE) {
        Serial.println("Ricevuta risposta in modalità attesa");
        
        // Cambia lo stato in modalità risposta
        currentWaitingState = WAITING_RESPONDED;
        
        // Inizia a lampeggiare (il lampeggio sarà gestito da updateWaitingModeBlink)
        blinkState = true;
        lastBlinkTime = millis();
        setRGBColor(255, 0, 0, false);
        
        // Inizializza il timer per il periodo di grazia
        responseModeStartTime = millis();
        canDisableWaitingMode = false;
        
        Serial.println("Modalità risposta attivata, inizia periodo di stabilizzazione");
    }
}

/**
 * Aggiorna il lampeggio nella modalità risposta
 */
void updateWaitingModeBlink() {
    if (currentWaitingState == WAITING_RESPONDED) {
        unsigned long currentTime = millis();
        
        if (currentTime - lastBlinkTime > WAITING_BLINK_INTERVAL) {
            lastBlinkTime = currentTime;
            blinkState = !blinkState;
            
            // Utilizziamo setRGBColor direttamente invece di fadeFromTo
            if (blinkState) {
                // Accendi rosso
                setRGBColor(255, 0, 0, false);
            } else {
                // Spegni
                setRGBColor(0, 0, 0, false);
            }
        }
    }
}

/**
 * Verifica se la lampada è in modalità attesa
 */
bool isInWaitingMode() {
    // Ritorna sempre false in quanto la modalità attesa è ora disabilitata
    return false;
}

/**
 * Pubblica lo stato di modalità attesa
 */
void notifyWaitingModeState(char state) {
    /* // MQTT code disabled
    if (!mqttClient.connected()) {
        return;
    }
    
    // Utilizziamo la nuova funzione dedicata per la pubblicazione MQTT
    publishWaitingModeState(state);
    */
}

/**
 * Invia risposta alla modalità attesa di un'altra lampada
 */
void sendWaitingModeResponse() {
    /* // MQTT code disabled
    if (!mqttClient.connected()) {
        return;
    }
    
    Serial.println("Invio risposta alla modalità attesa");
    
    // Formato del payload: LAMP_ID:R:TIMESTAMP
    // Dove R = Responded
    publishWaitingModeState('R');
    */
    
    // Imposta il LED rosso lampeggiante per conferma visiva locale
    currentWaitingState = WAITING_RESPONDED;
    blinkState = true;
    lastBlinkTime = millis();
    setRGBColor(255, 0, 0, false);
    
    // Inizializza il timer per il periodo di grazia
    responseModeStartTime = millis();
    canDisableWaitingMode = false;
    
    Serial.println("Modalità risposta attivata, inizia periodo di stabilizzazione");
}

/**
 * Gestisce i messaggi per la modalità attesa
 */
void handleWaitingModeMessage(String lampId, char status) {
    /* // MQTT code disabled
    Serial.print("Messaggio modalità attesa da ");
    Serial.print(lampId);
    Serial.print(": ");
    Serial.println(status);
    
    // Previeni l'elaborazione di messaggi durante la disattivazione
    static unsigned long lastOffMessageTime = 0;
    unsigned long currentTime = millis();
    
    switch (status) {
        case 'W': // Waiting
            // Se abbiamo ricevuto di recente (entro 5 secondi) un messaggio 'O', ignora i messaggi 'W'
            if (currentTime - lastOffMessageTime < 5000) {
                Serial.println("Messaggio 'W' ignorato - troppo vicino a una recente disattivazione");
                return;
            }
            
            // Un'altra lampada è in attesa, imposta la nostra come rossa fissa
            if (currentWaitingState == WAITING_OFF) {
                // Impostiamo le variabili per tracciare che un'altra lampada è in attesa
                otherLampWaiting = true;
                waitingLampId = lampId;
                
                setRGBColor(255, 0, 0, false);
                Serial.println("Altra lampada in attesa - premere il pulsante per rispondere");
            }
            break;
            
        case 'R': // Responded
            // Qualcuno ha risposto, se siamo in attesa diventiamo lampeggianti
            if (currentWaitingState == WAITING_ACTIVE) {
                handleWaitingModeResponse();
            }
            break;
            
        case 'O': // Off
            // Aggiorna il timestamp dell'ultimo messaggio 'O'
            lastOffMessageTime = currentTime;
            
            // L'altra parte ha terminato, spegniamo tutto
            if (currentWaitingState != WAITING_OFF) {
                // Chiamiamo deactivateWaitingMode con false per non inviare un altro messaggio MQTT
                deactivateWaitingMode(false);
                Serial.println("Modalità attesa disattivata in risposta al messaggio MQTT");
            }
            // Reset anche se eravamo in attesa di rispondere
            otherLampWaiting = false;
            waitingLampId = "";
            canDisableWaitingMode = false;
            responseModeStartTime = 0;
            blinkState = false;
            break;
            
        default:
            // Stato sconosciuto, ignora
            break;
    }
    */
} 