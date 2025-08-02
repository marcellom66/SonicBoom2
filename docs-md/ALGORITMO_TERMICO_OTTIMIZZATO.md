# 🔥 ALGORITMO CARICA TERMICA OTTIMIZZATA - NAUTICO

## 🎯 OBIETTIVO: 30-45 MINUTI MAX (SICUREZZA NAUTICA)

### 📊 PARAMETRI DINAMICI BASATI SU TEMPERATURA

```cpp
// CALCOLO PARAMETRI DINAMICI IN BASE A TEMPERATURA
struct ThermalParameters {
    float max_current;
    float gap_tolerance; 
    float increment_step;
    float wait_time;
    String risk_level;
};

ThermalParameters calculateThermalParams(float temp_celsius) {
    ThermalParameters params;
    
    if (temp_celsius < 35°C) {
        // 🟢 FREDDO: MASSIMA AGGRESSIVITÀ
        params.max_current = 25.0A;      // Corrente massima
        params.gap_tolerance = 1.0V;     // Gap permesso alto
        params.increment_step = 1.5V;    // Step grandi
        params.wait_time = 10s;          // Attesa ridotta
        params.risk_level = "BASSO";
        
    } else if (temp_celsius < 50°C) {
        // 🟡 TIEPIDO: AGGRESSIVITÀ MODERATA  
        params.max_current = 20.0A;
        params.gap_tolerance = 0.8V;
        params.increment_step = 1.0V;
        params.wait_time = 15s;
        params.risk_level = "MEDIO";
        
    } else if (temp_celsius < 65°C) {
        // 🟠 CALDO: CONSERVATIVO
        params.max_current = 15.0A;
        params.gap_tolerance = 0.5V;
        params.increment_step = 0.7V;
        params.wait_time = 20s;
        params.risk_level = "ALTO";
        
    } else if (temp_celsius < 80°C) {
        // 🔴 MOLTO CALDO: SICUREZZA
        params.max_current = 10.0A;
        params.gap_tolerance = 0.3V;
        params.increment_step = 0.5V;
        params.wait_time = 30s;
        params.risk_level = "CRITICO";
        
    } else {
        // 🚨 EMERGENZA: MINIMAL SAFE
        params.max_current = 5.0A;
        params.gap_tolerance = 0.2V;
        params.increment_step = 0.2V;
        params.wait_time = 60s;
        params.risk_level = "EMERGENZA";
    }
    
    return params;
}
```

## ⚡ ALGORITMO OTTIMIZZATO NAUTICO

### FASE 1: PRECARICA TERMICA (0V → 2V)
```cpp
void fastPrecharge(float target_precharge = 2.0V) {
    float temp = read_temperature();
    ThermalParameters params = calculateThermalParams(temp);
    
    Serial.println("🚢 PRECARICA NAUTICA ACCELERATA");
    Serial.println("   Temperatura: " + String(temp, 1) + "°C");
    Serial.println("   Rischio termico: " + params.risk_level);
    Serial.println("   Corrente max: " + String(params.max_current, 1) + "A");
    
    // Precarica con batteria a corrente ottimizzata
    enable_battery_charging();
    set_current_limit(min(params.max_current, 15.0A)); // Max 15A precarica
    
    while (SC < target_precharge) {
        temp = read_temperature();
        
        // Aggiustamento dinamico corrente
        if (temp > 70°C) {
            reduce_current(0.8); // Riduci 20%
        } else if (temp < 40°C) {
            increase_current(1.1); // Aumenta 10%
        }
        
        wait(5_seconds); // Controllo veloce in precarica
    }
    
    Serial.println("✅ PRECARICA COMPLETATA in " + elapsed_time + " minuti");
}
```

### FASE 2: CARICA DC/DC TERMICA AGGRESSIVA
```cpp
void aggressiveThermalCharging(float target_voltage) {
    float dc_voltage = 8.0V;
    float temp = read_temperature();
    
    while (SC < target_voltage - 0.2V) {
        // AGGIORNAMENTO PARAMETRI TERMICI OGNI CICLO
        temp = read_temperature();
        ThermalParameters params = calculateThermalParams(temp);
        
        Serial.println("🔥 CONTROLLO TERMICO:");
        Serial.println("   Temp: " + String(temp, 1) + "°C (" + params.risk_level + ")");
        Serial.println("   Max corrente: " + String(params.max_current, 1) + "A");
        Serial.println("   Gap tolleranza: " + String(params.gap_tolerance, 1) + "V");
        
        // LETTURA GAP
        float C = read_dcdc_voltage();
        float SC = read_supercap_real();
        float gap = C - SC;
        
        Serial.println("   Gap attuale: " + String(gap, 1) + "V");
        
        // CONTROLLO GAP DINAMICO
        if (gap <= params.gap_tolerance) {
            // SC HA RAGGIUNTO LIVELLO → INCREMENTA
            
            // CALCOLO INCREMENTO PROGRESSIVO BASATO SU DISTANZA
            float distance_percentage = (SC / target_voltage) * 100.0f;
            float increment;
            
            if (distance_percentage < 60%) {
                increment = params.increment_step * 1.5f; // MASSIMA VELOCITÀ
            } else if (distance_percentage < 85%) {
                increment = params.increment_step;        // VELOCITÀ NORMALE
            } else {
                increment = params.increment_step * 0.7f; // RALLENTA VICINO TARGET
            }
            
            dc_voltage += increment;
            dc_voltage = min(dc_voltage, target_voltage - 0.3f); // Sicurezza
            
            // IMPOSTA CORRENTE TERMICA
            set_current_limit(params.max_current);
            set_dcdc_voltage(dc_voltage);
            
            Serial.println("🚀 INCREMENTO TERMICO:");
            Serial.println("   Nuovo DC/DC: " + String(dc_voltage, 1) + "V (+" + String(increment, 1) + "V)");
            Serial.println("   Corrente: " + String(params.max_current, 1) + "A");
            Serial.println("   Progresso: " + String(distance_percentage, 1) + "%");
            
        } else {
            Serial.println("⏳ ATTESA TERMICA: Gap " + String(gap, 1) + "V > " + String(params.gap_tolerance, 1) + "V");
        }
        
        // ATTESA DINAMICA BASATA SU TEMPERATURA
        wait(params.wait_time);
    }
}
```

## 📊 TEMPI STIMATI PER TEMPERATURA

### 🟢 CONDIZIONI FREDDE (< 35°C)
```
Parametri: 25A, gap 1.0V, step 1.5V, wait 10s
Precarica (0→2V): 8-12 minuti
DC/DC (2→14V): 18-25 minuti  
TOTALE: 26-37 minuti ✅ PERFETTO NAUTICO
```

### 🟡 CONDIZIONI NORMALI (35-50°C)
```
Parametri: 20A, gap 0.8V, step 1.0V, wait 15s
Precarica (0→2V): 10-15 minuti
DC/DC (2→14V): 25-35 minuti
TOTALE: 35-50 minuti ✅ ACCETTABILE NAUTICO
```

### 🟠 CONDIZIONI CALDE (50-65°C)
```
Parametri: 15A, gap 0.5V, step 0.7V, wait 20s
Precarica (0→2V): 15-20 minuti
DC/DC (2→14V): 35-45 minuti
TOTALE: 50-65 minuti ⚠️ LIMITE NAUTICO
```

### 🔴 CONDIZIONI CRITICHE (65-80°C)
```
Parametri: 10A, gap 0.3V, step 0.5V, wait 30s
Precarica (0→2V): 20-30 minuti
DC/DC (2→14V): 50-70 minuti
TOTALE: 70-100 minuti ❌ SOLO PER EMERGENZA
```

## 🚢 STRATEGIA NAUTICA INTELLIGENTE

### MODALITÀ AUTOMATICA
```cpp
void smartNauticalCharging() {
    float initial_temp = read_temperature();
    
    if (initial_temp < 50°C) {
        Serial.println("🟢 MODALITÀ VELOCE NAUTICA: Carica in 30-45 min");
        aggressiveThermalCharging();
        
    } else if (initial_temp < 70°C) {
        Serial.println("🟡 MODALITÀ BILANCIATA: Carica in 45-65 min");
        moderateThermalCharging();
        
    } else {
        Serial.println("🔴 MODALITÀ SICUREZZA: Carica in 70-100 min");
        safeThermalCharging();
        
        // AVVISO CRITICO
        Serial.println("⚠️ ATTENZIONE: Temperatura " + String(initial_temp) + "°C alta!");
        Serial.println("🚢 CONSIDERA: Spegnere carichi non essenziali");
        Serial.println("💨 VENTILAZIONE: Migliorare raffreddamento se possibile");
    }
}
```

### OVERRIDE MANUALE EMERGENZA
```cpp
void emergencyFastCharge() {
    Serial.println("🚨 CARICA EMERGENZA NAUTICA - MASSIMA VELOCITÀ");
    Serial.println("⚠️ ATTENZIONE: Monitoraggio temperatura critico!");
    
    // Parametri emergenza: rischio accettabile per sicurezza nautica
    float emergency_current = 30.0A;  // Oltre limiti normali
    float emergency_gap = 1.5V;       // Gap alto permesso
    float emergency_step = 2.0V;      // Step enormi
    
    // SOLO se temperatura iniziale < 60°C
    if (read_temperature() < 60°C) {
        aggressiveEmergencyCharge(emergency_current, emergency_gap, emergency_step);
        Serial.println("🎯 TARGET: Carica in 20-30 minuti");
    } else {
        Serial.println("❌ TEMPERATURA TROPPO ALTA per modalità emergenza");
    }
}
```

## 🎯 RISULTATI ATTESI

### ✅ CONDIZIONI IDEALI (Temp < 40°C)
- **Tempo totale**: 25-35 minuti
- **Sicurezza nautica**: PERFETTA
- **Stress termico**: MINIMO

### ✅ CONDIZIONI NORMALI (Temp 40-60°C)  
- **Tempo totale**: 35-55 minuti
- **Sicurezza nautica**: BUONA
- **Stress termico**: ACCETTABILE

### ⚠️ CONDIZIONI DIFFICILI (Temp > 60°C)
- **Tempo totale**: 55-90 minuti  
- **Sicurezza nautica**: LIMITE
- **Stress termico**: MONITORAGGIO CRITICO 