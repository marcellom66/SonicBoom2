/**
 * @file supercap_charger_corrections.cpp
 * @brief Implementazione delle correzioni avanzate per il calcolo della capacità
 * @details Metodi per correzione temperatura, ESR e calcolo incertezza
 */

#include "supercap_charger.h"
#include "../core/debug_config.h"
#include <math.h>

// === CORREZIONI AVANZATE PER CALCOLO CAPACITÀ ===

float SupercapCharger::applyTemperatureCorrection(float raw_capacitance, float temperature_celsius, float reference_temp) {
    
    debugLog("🌡️ CORREZIONE TEMPERATURA:");
    debugLog("   Capacità grezza: " + String(raw_capacitance, 0) + "F");
    debugLog("   Temperatura: " + String(temperature_celsius, 1) + "°C");
    debugLog("   Riferimento: " + String(reference_temp, 1) + "°C");
    
    // Coefficiente tipico per supercondensatori: -0.5%/°C
    const float TEMP_COEFFICIENT = -0.005f; // -0.5%/°C
    
    // Calcola la differenza di temperatura
    float temp_difference = temperature_celsius - reference_temp;
    
    // Calcola il fattore di correzione
    float correction_factor = 1.0f + (TEMP_COEFFICIENT * temp_difference);
    
    // Applica la correzione
    float corrected_capacitance = raw_capacitance * correction_factor;
    
    debugLog("📊 RISULTATO CORREZIONE TEMPERATURA:");
    debugLog("   ΔT: " + String(temp_difference, 1) + "°C");
    debugLog("   Fattore: " + String(correction_factor, 4));
    debugLog("   Capacità corretta: " + String(corrected_capacitance, 0) + "F");
    
    return corrected_capacitance;
}

float SupercapCharger::estimateESR(float voltage_drop, float current) {
    
    debugLog("⚡ STIMA ESR:");
    debugLog("   Caduta tensione: " + String(voltage_drop, 3) + "V");
    debugLog("   Corrente: " + String(current, 3) + "A");
    
    // Validazione parametri
    if (current <= 0 || voltage_drop <= 0) {
        debugLog("❌ ERRORE: Parametri non validi per stima ESR");
        return 0.020f; // Valore tipico di fallback
    }
    
    // Legge di Ohm: R = V / I
    float estimated_esr = voltage_drop / current;
    
    // Limita a valori ragionevoli per supercondensatori (5-100mΩ)
    if (estimated_esr < 0.005f) {
        estimated_esr = 0.005f; // 5mΩ minimo
        debugLog("⚠️ ESR limitata al minimo: 5mΩ");
    } else if (estimated_esr > 0.100f) {
        estimated_esr = 0.100f; // 100mΩ massimo
        debugLog("⚠️ ESR limitata al massimo: 100mΩ");
    }
    
    debugLog("📊 ESR STIMATA: " + String(estimated_esr * 1000, 1) + "mΩ");
    
    // Memorizza la stima per utilizzi futuri
    _status.esr_estimate = estimated_esr;
    
    return estimated_esr;
}

float SupercapCharger::applyESRCorrection(float raw_voltage, float current, float esr_ohms) {
    
    // Validazione parametri
    if (current <= 0 || esr_ohms <= 0) {
        return raw_voltage; // Nessuna correzione se parametri non validi
    }
    
    // Calcola la caduta di tensione dovuta all'ESR
    float voltage_drop = current * esr_ohms;
    
    // La tensione reale del supercondensatore è maggiore della tensione misurata
    // perché la misurazione include la caduta ESR
    float corrected_voltage = raw_voltage + voltage_drop;
    
    debugLog("🔧 CORREZIONE ESR:");
    debugLog("   V misurata: " + String(raw_voltage, 3) + "V");
    debugLog("   Caduta ESR: " + String(voltage_drop, 3) + "V");
    debugLog("   V corretta: " + String(corrected_voltage, 3) + "V");
    
    return corrected_voltage;
}

float SupercapCharger::calculateUncertainty(float capacitance_value, float voltage_precision, 
                                          float current_precision, float time_precision) {
    
    debugLog("📊 CALCOLO INCERTEZZA:");
    debugLog("   Capacità: " + String(capacitance_value, 0) + "F");
    debugLog("   Precisione V: ±" + String(voltage_precision, 3) + "V");
    debugLog("   Precisione I: ±" + String(current_precision, 3) + "A");
    debugLog("   Precisione t: ±" + String(time_precision, 1) + "s");
    
    // Calcola incertezza relativa basata sulla formula C = Q/ΔV = (I×t)/ΔV
    // Usando propagazione degli errori per funzioni moltiplicative/divisive
    
    // Assumi valori tipici se non disponibili
    float typical_voltage_change = 2.0f; // 2V tipico per supercap
    float typical_current = 5.0f; // 5A tipico
    float typical_time = 30.0f; // 30s tipico
    
    // Incertezza relativa per ogni componente
    float voltage_uncertainty_rel = voltage_precision / typical_voltage_change;
    float current_uncertainty_rel = current_precision / typical_current;
    float time_uncertainty_rel = time_precision / typical_time;
    
    // Incertezza combinata (formula per funzioni moltiplicative/divisive)
    float combined_uncertainty_rel = sqrt(
        pow(voltage_uncertainty_rel, 2) + 
        pow(current_uncertainty_rel, 2) + 
        pow(time_uncertainty_rel, 2)
    );
    
    // Incertezza assoluta
    float absolute_uncertainty = capacitance_value * combined_uncertainty_rel;
    
    // Aggiungi incertezza sistematica (temperatura, ESR, non-linearità)
    float systematic_uncertainty = capacitance_value * 0.05f; // 5% tipico
    
    // Incertezza totale
    float total_uncertainty = sqrt(
        pow(absolute_uncertainty, 2) + 
        pow(systematic_uncertainty, 2)
    );
    
    debugLog("📊 RISULTATO INCERTEZZA:");
    debugLog("   Incertezza statistica: ±" + String(absolute_uncertainty, 0) + "F");
    debugLog("   Incertezza sistematica: ±" + String(systematic_uncertainty, 0) + "F");
    debugLog("   Incertezza totale: ±" + String(total_uncertainty, 0) + "F");
    debugLog("   Incertezza relativa: ±" + String(combined_uncertainty_rel * 100, 1) + "%");
    
    return total_uncertainty;
}

// === METODI AUSILIARI ===

bool SupercapCharger::updateESREstimate() {
    
    debugLog("🔄 AGGIORNAMENTO STIMA ESR:");
    
    // Richiede dati di carica attivi
    if (_status.current_filtered < 1.0f || _status.supercap_voltage < 1.0f) {
        debugLog("❌ Dati insufficienti per aggiornare ESR");
        return false;
    }
    
    // Cerca una variazione rapida di tensione (tipica dell'inizio carica)
    static float last_voltage = 0.0f;
    static unsigned long last_time = 0;
    static bool initial_drop_detected = false;
    
    unsigned long current_time = millis();
    
    if (last_voltage > 0 && (current_time - last_time) < 1000) { // Entro 1 secondo
        float voltage_change = _status.supercap_voltage - last_voltage;
        float time_change = (current_time - last_time) / 1000.0f;
        
        // Cerca una caduta iniziale rapida (tipica dell'ESR)
        if (voltage_change < -0.1f && !initial_drop_detected) {
            float voltage_drop = abs(voltage_change);
            float new_esr = estimateESR(voltage_drop, _status.current_filtered);
            
            debugLog("✅ ESR aggiornata: " + String(new_esr * 1000, 1) + "mΩ");
            initial_drop_detected = true;
            
            return true;
        }
    }
    
    // Aggiorna i valori per la prossima iterazione
    last_voltage = _status.supercap_voltage;
    last_time = current_time;
    
    return false;
}

float SupercapCharger::getTemperatureForCorrection() {
    
    // Ottiene la temperatura dal sensore se disponibile
    if (_temp_sensor != nullptr) {
        std::vector<float> temperatures = _temp_sensor->readTemperatures();
        if (!temperatures.empty() && !isnan(temperatures[0])) {
            return temperatures[0]; // Usa la prima temperatura disponibile
        }
    }
    
    // Fallback a temperatura ambiente tipica
    return 25.0f; // 25°C
}

// === MEDIA STORICA CAPACITÀ ===

void SupercapCharger::addCapacitanceToHistory(float capacitance_value) {
    
    debugLog("📚 AGGIUNTA CAPACITÀ A STORICO:");
    debugLog("   Nuovo valore: " + String(capacitance_value, 0) + "F");
    
    // Validazione valore
    if (capacitance_value <= 0 || capacitance_value > 20000.0f) {
        debugLog("❌ Valore non valido, ignorato");
        return;
    }
    
    // Inserimento circolare nell'array
    _status.capacitance_history[_status.history_index] = capacitance_value;
    _status.history_index = (_status.history_index + 1) % 10; // Circolare
    
    // Aggiorna contatore (max 10)
    if (_status.history_count < 10) {
        _status.history_count++;
    }
    
    // Ricalcola media
    updateCapacitanceAverage();
    
    debugLog("   Valori storici: " + String(_status.history_count) + "/10");
    debugLog("   Media aggiornata: " + String(_status.capacitance_average, 0) + "F");
}

void SupercapCharger::updateCapacitanceAverage() {
    
    if (_status.history_count == 0) {
        _status.capacitance_average = 0.0f;
        return;
    }
    
    // Calcola media aritmetica dei valori validi
    float sum = 0.0f;
    for (int i = 0; i < _status.history_count; i++) {
        sum += _status.capacitance_history[i];
    }
    
    _status.capacitance_average = sum / _status.history_count;
    
    // Calcola anche deviazione standard per valutare stabilità
    if (_status.history_count > 1) {
        float variance = 0.0f;
        for (int i = 0; i < _status.history_count; i++) {
            float diff = _status.capacitance_history[i] - _status.capacitance_average;
            variance += diff * diff;
        }
        variance /= (_status.history_count - 1);
        float std_dev = sqrt(variance);
        
        debugLog("📊 STATISTICHE STORICHE:");
        debugLog("   Media: " + String(_status.capacitance_average, 0) + "F");
        debugLog("   Deviazione std: " + String(std_dev, 0) + "F");
        debugLog("   Stabilità: " + String((std_dev / _status.capacitance_average) * 100, 1) + "%");
        
        // Avviso se troppa variabilità
        if ((std_dev / _status.capacitance_average) > 0.1f) { // >10%
            debugLog("⚠️ AVVISO: Alta variabilità nelle misure di capacità");
        }
    }
}

float SupercapCharger::getHistoricalCapacitance() {
    
    if (_status.history_count == 0) {
        debugLog("❌ Nessun dato storico disponibile");
        return 0.0f;
    }
    
    debugLog("📊 CAPACITÀ STORICA:");
    debugLog("   Campioni: " + String(_status.history_count) + "/10");
    debugLog("   Media: " + String(_status.capacitance_average, 0) + "F");
    
    return _status.capacitance_average;
}

void SupercapCharger::clearCapacitanceHistory() {
    
    _status.history_count = 0;
    _status.history_index = 0;
    _status.capacitance_average = 0.0f;
    
    // Azzera array
    for (int i = 0; i < 10; i++) {
        _status.capacitance_history[i] = 0.0f;
    }
    
    debugLog("🗑️ Storico capacità azzerato");
}