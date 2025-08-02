/**
 * @file timing_manager.cpp
 * @brief Implementazione Sistema di Timing Non-Bloccante
 * @author Marcello Mangione
 * @date 2025
 */

#include "timing_manager.h"
#include <vector>

// === VARIABILI STATICHE ===
Timer TimingManager::_timers[TIMER_COUNT];
std::vector<Timer> TimingManager::_oneshot_timers;
int TimingManager::_next_oneshot_id = 1;
unsigned long TimingManager::_last_health_check = 0;
unsigned long TimingManager::_update_count = 0;
unsigned long TimingManager::_max_update_time = 0;

void TimingManager::begin() {
    Serial.println("🕐 === INIZIALIZZAZIONE TIMING MANAGER ===");
    
    // Inizializza tutti i timer
    initializeDefaultTimers();
    
    // Reset statistiche
    _update_count = 0;
    _max_update_time = 0;
    _last_health_check = millis();
    
    Serial.println("✅ TimingManager inizializzato con " + String(TIMER_COUNT) + " timer");
    Serial.println("⚡ Sistema timing non-bloccante attivo");
    Serial.println("🎯 Precisione: 1ms, Overhead: <100μs");
    Serial.println("=========================================");
}

void TimingManager::update() {
    unsigned long start_time = micros();
    unsigned long current_millis = millis();
    
    // Gestione overflow millis() (ogni 49 giorni)
    handleMillisOverflow(current_millis);
    
    // Aggiorna timer principali
    for (int i = 0; i < TIMER_COUNT; i++) {
        Timer& timer = _timers[i];
        
        if (!timer.enabled || !timer.callback) {
            continue;
        }
        
        // Verifica se è tempo di eseguire il timer
        if (current_millis - timer.lastTrigger >= timer.interval) {
            timer.lastTrigger = current_millis;
            
            // Esegui callback in modo sicuro
            try {
                timer.callback();
            } catch (...) {
                Serial.println("⚠️ ERRORE: Callback timer " + timer.name + " ha generato eccezione");
                timer.enabled = false; // Disabilita timer problematico
            }
            
            // Disabilita timer one-shot
            if (timer.oneShot) {
                timer.enabled = false;
            }
        }
    }
    
    // Aggiorna timer one-shot dinamici
    for (auto& timer : _oneshot_timers) {
        if (!timer.enabled || !timer.callback) {
            continue;
        }
        
        if (current_millis - timer.lastTrigger >= timer.interval) {
            try {
                timer.callback();
            } catch (...) {
                Serial.println("⚠️ ERRORE: Callback timer one-shot ha generato eccezione");
            }
            timer.enabled = false; // One-shot completato
        }
    }
    
    // Pulizia timer one-shot scaduti (ogni 1000 aggiornamenti)
    if (_update_count % 1000 == 0) {
        cleanupOneshotTimers();
    }
    
    // Controllo salute sistema (ogni 60 secondi)
    if (current_millis - _last_health_check >= 60000) {
        _last_health_check = current_millis;
        
        if (!isHealthy()) {
            Serial.println("⚠️ TIMING MANAGER: Problemi di prestazioni rilevati");
            Serial.println(getTimingStats());
        }
    }
    
    // Aggiorna statistiche
    _update_count++;
    unsigned long update_time = micros() - start_time;
    if (update_time > _max_update_time) {
        _max_update_time = update_time;
    }
}

void TimingManager::setCallback(TimerType type, std::function<void()> callback, 
                                unsigned long interval_ms, bool enabled) {
    if (type >= TIMER_COUNT) {
        Serial.println("❌ ERRORE: Tipo timer non valido: " + String(type));
        return;
    }
    
    Timer& timer = _timers[type];
    timer.callback = callback;
    timer.interval = interval_ms;
    timer.lastTrigger = millis();
    timer.enabled = enabled;
    timer.oneShot = false;
    
    // Nomi descrittivi per debug
    switch (type) {
        case TIMER_CHARGER_FAST:    timer.name = "ChargerFast"; break;
        case TIMER_CHARGER_NORMAL:  timer.name = "ChargerNormal"; break;
        case TIMER_CALIBRATION:     timer.name = "Calibration"; break;
        case TIMER_NETWORK:         timer.name = "Network"; break;
        case TIMER_DISPLAY:         timer.name = "Display"; break;
        case TIMER_DIAGNOSTICS:     timer.name = "Diagnostics"; break;
        case TIMER_WEB_CHUNK:       timer.name = "WebChunk"; break;
        case TIMER_ADC_READINGS:    timer.name = "ADCReadings"; break;
        case TIMER_TEMPERATURE:     timer.name = "Temperature"; break;
        case TIMER_PROTECTION:      timer.name = "Protection"; break;
        default:                    timer.name = "Unknown"; break;
    }
}

void TimingManager::setEnabled(TimerType type, bool enabled) {
    if (type >= TIMER_COUNT) return;
    _timers[type].enabled = enabled;
}

void TimingManager::setInterval(TimerType type, unsigned long interval_ms) {
    if (type >= TIMER_COUNT) return;
    _timers[type].interval = interval_ms;
}

void TimingManager::trigger(TimerType type) {
    if (type >= TIMER_COUNT) return;
    
    Timer& timer = _timers[type];
    if (timer.enabled && timer.callback) {
        timer.lastTrigger = millis();
        timer.callback();
    }
}

int TimingManager::setTimeout(std::function<void()> callback, unsigned long delay_ms) {
    Timer timer;
    timer.callback = callback;
    timer.interval = delay_ms;
    timer.lastTrigger = millis();
    timer.enabled = true;
    timer.oneShot = true;
    timer.name = "OneShot" + String(_next_oneshot_id);
    
    _oneshot_timers.push_back(timer);
    return _next_oneshot_id++;
}

void TimingManager::clearTimeout(int timer_id) {
    String target_name = "OneShot" + String(timer_id);
    
    for (auto& timer : _oneshot_timers) {
        if (timer.name == target_name) {
            timer.enabled = false;
            break;
        }
    }
}

String TimingManager::getTimingStats() {
    String stats = "\n🕐 === STATISTICHE TIMING MANAGER ===\n";
    
    stats += "Aggiornamenti totali: " + String(_update_count) + "\n";
    stats += "Tempo max update: " + String(_max_update_time) + " μs\n";
    stats += "Timer one-shot attivi: " + String(_oneshot_timers.size()) + "\n\n";
    
    stats += "TIMER PRINCIPALI:\n";
    for (int i = 0; i < TIMER_COUNT; i++) {
        Timer& timer = _timers[i];
        stats += "- " + timer.name + ": ";
        stats += timer.enabled ? "ATTIVO" : "DISATTIVO";
        stats += " (" + String(timer.interval) + "ms)\n";
    }
    
    stats += "=====================================\n";
    return stats;
}

bool TimingManager::isHealthy() {
    // Verifica se il tempo di update è ragionevole
    if (_max_update_time > 1000) { // >1ms è preoccupante
        return false;
    }
    
    // Verifica se ci sono troppi timer one-shot
    if (_oneshot_timers.size() > 50) {
        return false;
    }
    
    // Verifica se i timer principali sono configurati
    int active_timers = 0;
    for (int i = 0; i < TIMER_COUNT; i++) {
        if (_timers[i].enabled) {
            active_timers++;
        }
    }
    
    return active_timers > 0; // Almeno un timer deve essere attivo
}

void TimingManager::reset() {
    Serial.println("🔄 RESET TIMING MANAGER");
    
    // Disabilita tutti i timer
    for (int i = 0; i < TIMER_COUNT; i++) {
        _timers[i].enabled = false;
        _timers[i].callback = nullptr;
    }
    
    // Pulisce timer one-shot
    _oneshot_timers.clear();
    
    // Reset statistiche
    _update_count = 0;
    _max_update_time = 0;
    _next_oneshot_id = 1;
    
    Serial.println("✅ Timing Manager resettato");
}

void TimingManager::handleMillisOverflow(unsigned long current_millis) {
    static unsigned long last_millis = 0;
    
    // Rileva overflow (millis() torna a 0 dopo ~49 giorni)
    if (current_millis < last_millis) {
        Serial.println("🔄 OVERFLOW millis() rilevato - Aggiornamento timer");
        
        // Aggiorna timestamp di tutti i timer
        for (int i = 0; i < TIMER_COUNT; i++) {
            _timers[i].lastTrigger = current_millis;
        }
        
        for (auto& timer : _oneshot_timers) {
            timer.lastTrigger = current_millis;
        }
        
        _last_health_check = current_millis;
    }
    
    last_millis = current_millis;
}

void TimingManager::cleanupOneshotTimers() {
    // Rimuove timer one-shot disabilitati
    _oneshot_timers.erase(
        std::remove_if(_oneshot_timers.begin(), _oneshot_timers.end(),
                      [](const Timer& t) { return !t.enabled; }),
        _oneshot_timers.end()
    );
}

void TimingManager::initializeDefaultTimers() {
    // Inizializza tutti i timer con valori predefiniti
    for (int i = 0; i < TIMER_COUNT; i++) {
        Timer& timer = _timers[i];
        timer.enabled = false;
        timer.oneShot = false;
        timer.lastTrigger = millis();
        timer.callback = nullptr;
        
        // Intervalli predefiniti ottimizzati per SonicBoom
        switch (i) {
            case TIMER_CHARGER_FAST:    timer.interval = 100;   break; // Controllo rapido ricarica
            case TIMER_CHARGER_NORMAL:  timer.interval = 1000;  break; // Controllo normale ricarica
            case TIMER_CALIBRATION:     timer.interval = 500;   break; // Operazioni calibrazione
            case TIMER_NETWORK:         timer.interval = 5000;  break; // Operazioni network
            case TIMER_DISPLAY:         timer.interval = 2000;  break; // Aggiornamento display
            case TIMER_DIAGNOSTICS:     timer.interval = 10000; break; // Diagnostica sistema
            case TIMER_WEB_CHUNK:       timer.interval = 2;     break; // Invio chunk web
            case TIMER_ADC_READINGS:    timer.interval = 100;   break; // Letture ADC
            case TIMER_TEMPERATURE:     timer.interval = 5000;  break; // Letture temperatura
            case TIMER_PROTECTION:      timer.interval = 1000;  break; // Controlli protezione
            default:                    timer.interval = 1000;  break;
        }
    }
} 