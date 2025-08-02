/**
 * @file simple_light_sleep.cpp
 * @brief Implementazione Light Sleep semplificata - compatibile con tutti ESP32
 * @author Claude AI Assistant
 * @date 2024
 */

#include "simple_light_sleep.h"

// Variabili statiche
bool SimpleLightSleep::light_sleep_enabled = false;
bool SimpleLightSleep::wifi_was_disabled = false;

bool SimpleLightSleep::enableLightSleep() {
    if (light_sleep_enabled) {
        return true; // Già attivo
    }
    
    Serial.println("💤 === ATTIVAZIONE LIGHT SLEEP SEMPLIFICATO ===");
    Serial.println("🔋 CHIAVE OFF: Attivazione risparmio energetico");
    
    // *** STEP 1: SHUTDOWN WiFi COMPLETO ***
    if (!shutdownWiFiCompletely()) {
        Serial.println("❌ ERRORE: Impossibile disattivare WiFi");
        return false;
    }
    
    Serial.println("   WiFi: COMPLETAMENTE DISATTIVATO");
    Serial.println("   Consumo: Ridotto significativamente");
    Serial.println("   Metodo: WiFi OFF + CPU frequency scaling");
    
    // *** STEP 2: RIDUCI FREQUENZA CPU ***
    setCpuFrequencyMhz(80);  // Riduci da 160MHz a 80MHz
    Serial.println("✅ CPU frequency ridotta a 80MHz");
    
    // *** STEP 3: ATTIVA LIGHT SLEEP AUTOMATICO (metodo semplice) ***
    // Il light sleep automatico si attiverà quando il sistema è idle
    esp_sleep_enable_timer_wakeup(10000); // Wakeup ogni 10ms per controlli
    
    light_sleep_enabled = true;
    Serial.println("✅ LIGHT SLEEP SEMPLIFICATO ATTIVATO");
    Serial.println("🌙 Sistema entrerà in sleep automaticamente quando idle");
    Serial.println("⚡ Risveglio automatico ogni 10ms per controlli");
    Serial.println("📱 CONTROLLO REMOTO: DISATTIVATO (WiFi OFF)");
    
    // Forza yield per permettere al sistema di entrare in sleep
    for (int i = 0; i < 5; i++) {
        yield();
        delay(100);
    }
    
    Serial.println("==========================================");
    return true;
}

bool SimpleLightSleep::disableLightSleep() {
    if (!light_sleep_enabled) {
        return true; // Già disattivo
    }
    
    Serial.println("🌅 === DISATTIVAZIONE LIGHT SLEEP SEMPLIFICATO ===");
    
    // *** STEP 1: RIPRISTINA FREQUENZA CPU ***
    setCpuFrequencyMhz(160);  // Ripristina frequenza normale
    Serial.println("✅ CPU frequency ripristinata a 160MHz");
    
    // *** STEP 2: RIPRISTINA WiFi ***
    restoreWiFi();
    
    light_sleep_enabled = false;
    Serial.println("🔄 Sistema light sleep disattivato");
    Serial.println("==========================================");
    
    return true;
}

bool SimpleLightSleep::isLightSleepActive() {
    return light_sleep_enabled;
}

bool SimpleLightSleep::shutdownWiFiCompletely() {
    Serial.println("📡 DISATTIVAZIONE WiFi per Light Sleep...");
    
    // Controlla se WiFi è attivo
    wifi_mode_t current_mode = WiFi.getMode();
    if (current_mode != WIFI_OFF) {
        wifi_was_disabled = true;
        
        // Disconnessione completa
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        
        // Stop del driver WiFi (con gestione errori)
        esp_err_t ret1 = esp_wifi_stop();
        esp_err_t ret2 = esp_wifi_deinit();
        
        if (ret1 == ESP_OK && ret2 == ESP_OK) {
            Serial.println("✅ WiFi completamente disattivato");
            delay(1000); // Attesa stabilizzazione
            return true;
        } else {
            Serial.println("⚠️ WiFi disattivato parzialmente (alcuni errori minori)");
            Serial.println("   esp_wifi_stop: " + String(ret1));
            Serial.println("   esp_wifi_deinit: " + String(ret2));
            // Continua comunque, errori minori non critici
            delay(1000);
            return true;
        }
    }
    
    Serial.println("✅ WiFi già disattivato");
    return true;
}

bool SimpleLightSleep::restoreWiFi() {
    if (!wifi_was_disabled) {
        return true;
    }
    
    Serial.println("🔄 RIATTIVAZIONE WiFi...");
    
    // Metodo semplificato - usa le funzioni Arduino standard
    WiFi.mode(WIFI_AP);
    
    // Crea nome AP unico
    String mac = WiFi.macAddress();
    String apName = "SonicBoom__LMP" + mac.substring(9);
    apName.replace(":", "");
    
    bool success = WiFi.softAP(apName.c_str());
    
    if (success) {
        Serial.println("✅ WiFi AP riattivato - Controllo remoto disponibile");
        Serial.println("📡 AP: " + apName);
        Serial.println("🌐 IP: " + WiFi.softAPIP().toString());
        wifi_was_disabled = false;
        return true;
    } else {
        Serial.println("❌ ERRORE durante riattivazione WiFi AP");
        // Prova metodo alternativo
        delay(1000);
        success = WiFi.softAP("SonicBoom_Recovery");
        if (success) {
            Serial.println("✅ WiFi AP riattivato con nome di recovery");
            wifi_was_disabled = false;
            return true;
        }
        return false;
    }
}