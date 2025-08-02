/**
 * @file test_tasti.cpp
 * @brief Test semplice per verificare il funzionamento dei tasti KEY1 e KEY2
 * @author Marcello Mangione
 * @date 2024
 * 
 * Programma di test per verificare che i tasti su GPIO5 e GPIO15 funzionino correttamente.
 * Mostra lo stato dei tasti sul monitor seriale e conta le pressioni.
 */

#include <Arduino.h>

// Definizione pin tasti (come nel progetto principale)
#define PIN_KEY1      5   // GPIO5_MTDI_CH5
#define PIN_KEY2      15  // GPIO15_JTAG

// Variabili per il debounce
unsigned long lastKey1Press = 0;
unsigned long lastKey2Press = 0;
const unsigned long DEBOUNCE_DELAY = 200; // 200ms di debounce

// Contatori pressioni
int key1Count = 0;
int key2Count = 0;

// Stati precedenti per rilevare i cambiamenti
bool lastKey1State = HIGH;
bool lastKey2State = HIGH;

void setup() {
    // Inizializza comunicazione seriale
    Serial.begin(115200);
    delay(1000);
    
    Serial.println("\n=== TEST TASTI SONIC BOOM ===");
    Serial.println("GPIO5 (KEY1) e GPIO15 (KEY2)");
    Serial.println("==============================");
    
    // Configura i pin dei tasti come input con pull-up
    pinMode(PIN_KEY1, INPUT_PULLUP);
    pinMode(PIN_KEY2, INPUT_PULLUP);
    
    Serial.println("✅ Pin configurati:");
    Serial.println("   KEY1: GPIO5 (INPUT_PULLUP)");
    Serial.println("   KEY2: GPIO15 (INPUT_PULLUP)");
    Serial.println("\n🔘 Logica: Premuto = LOW, Non premuto = HIGH");
    Serial.println("📊 Premi i tasti per vedere i risultati...\n");
    
    // Mostra stato iniziale
    Serial.print("Stato iniziale - KEY1: ");
    Serial.print(digitalRead(PIN_KEY1) ? "HIGH (non premuto)" : "LOW (premuto)");
    Serial.print(" | KEY2: ");
    Serial.println(digitalRead(PIN_KEY2) ? "HIGH (non premuto)" : "LOW (premuto)");
    Serial.println();
}

void loop() {
    // Leggi lo stato attuale dei tasti
    bool currentKey1State = digitalRead(PIN_KEY1);
    bool currentKey2State = digitalRead(PIN_KEY2);
    
    // Controlla KEY1
    if (currentKey1State != lastKey1State) {
        if (millis() - lastKey1Press > DEBOUNCE_DELAY) {
            if (currentKey1State == LOW) {
                // Tasto premuto
                key1Count++;
                Serial.print("🔴 KEY1 PREMUTO! ");
                Serial.print("(Pressione #");
                Serial.print(key1Count);
                Serial.print(") - GPIO5 = LOW");
                Serial.print(" | Tempo: ");
                Serial.print(millis());
                Serial.println("ms");
            } else {
                // Tasto rilasciato
                Serial.print("⚪ KEY1 rilasciato - GPIO5 = HIGH");
                Serial.print(" | Tempo: ");
                Serial.print(millis());
                Serial.println("ms");
            }
            lastKey1Press = millis();
        }
        lastKey1State = currentKey1State;
    }
    
    // Controlla KEY2
    if (currentKey2State != lastKey2State) {
        if (millis() - lastKey2Press > DEBOUNCE_DELAY) {
            if (currentKey2State == LOW) {
                // Tasto premuto
                key2Count++;
                Serial.print("🔵 KEY2 PREMUTO! ");
                Serial.print("(Pressione #");
                Serial.print(key2Count);
                Serial.print(") - GPIO15 = LOW");
                Serial.print(" | Tempo: ");
                Serial.print(millis());
                Serial.println("ms");
            } else {
                // Tasto rilasciato
                Serial.print("⚪ KEY2 rilasciato - GPIO15 = HIGH");
                Serial.print(" | Tempo: ");
                Serial.print(millis());
                Serial.println("ms");
            }
            lastKey2Press = millis();
        }
        lastKey2State = currentKey2State;
    }
    
    // Mostra statistiche ogni 10 secondi
    static unsigned long lastStatsTime = 0;
    if (millis() - lastStatsTime > 10000) {
        Serial.println("\n📊 === STATISTICHE ===");
        Serial.print("KEY1 (GPIO5): ");
        Serial.print(key1Count);
        Serial.println(" pressioni totali");
        Serial.print("KEY2 (GPIO15): ");
        Serial.print(key2Count);
        Serial.println(" pressioni totali");
        Serial.print("Stato attuale - KEY1: ");
        Serial.print(digitalRead(PIN_KEY1) ? "HIGH" : "LOW");
        Serial.print(" | KEY2: ");
        Serial.println(digitalRead(PIN_KEY2) ? "HIGH" : "LOW");
        Serial.println("========================\n");
        lastStatsTime = millis();
    }
    
    // Test combinazione tasti
    if (currentKey1State == LOW && currentKey2State == LOW) {
        static unsigned long lastComboMessage = 0;
        if (millis() - lastComboMessage > 1000) {
            Serial.println("🟡 ENTRAMBI I TASTI PREMUTI INSIEME!");
            lastComboMessage = millis();
        }
    }
    
    // Piccolo delay per non sovraccaricare il processore
    delay(10);
} 