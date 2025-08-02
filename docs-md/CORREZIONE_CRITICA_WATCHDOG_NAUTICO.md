# 🚨 CORREZIONE CRITICA: WATCHDOG NAUTICO BUG

## **PROBLEMA IDENTIFICATO**

### **Root Cause Analysis Completa**

**OSSERVAZIONE INIZIALE**: L'utente ha notato che il sistema riattivava il DC/DC a 13.943V invece di aspettare il Vmin (13.5V), violando la logica del trucco nautico.

### **SEQUENZA DEGLI EVENTI (BUG)**
1. ✅ **Trucco nautico si attiva correttamente** a 14.112V (Vmax - 0.4V)
2. ✅ **Va in mantenimento** e disconnette tutte le fonti
3. ❌ **PROBLEMA**: Resta in mantenimento per 181 secondi
4. ❌ **WATCHDOG si attiva** per `TIMEOUT_TENSIONE (3min senza progressi)`
5. ❌ **resetChargerSafely()** viene chiamato
6. ❌ **Riattiva carica PREMATURAMENTE** a 13.943V

### **ANALISI DETTAGLIATA DEI BUG**

#### **BUG #1: Logica di Riattivazione Errata nel Watchdog**

**Codice problematico in `resetChargerSafely()`**:
```cpp
// PRIMA (ERRATO)
if (current_voltage < _config.target_voltage - 0.5f) {  // 14.5V - 0.5V = 14.0V
    startCharging(); // Riattiva a 13.943V < 14.0V ← SBAGLIATO!
}
```

**CALCOLO ERRATO**:
- Tensione attuale: 13.943V
- Target: 14.5V
- Soglia errata: 14.5V - 0.5V = 14.0V
- Test: 13.943V < 14.0V → **TRUE** → Riattiva (SBAGLIATO!)

**DOVREBBE USARE VMIN**:
- Vmin configurato: 13.5V
- Test corretto: 13.943V <= 13.5V → **FALSE** → Non riattivare

#### **BUG #2: Timeout Watchdog Troppo Aggressivo**

**Problema**: WATCHDOG_VOLTAGE_TIMEOUT = 3 minuti è troppo breve per il mantenimento nautico.

**Scenario Normale**:
- Trucco nautico si attiva a 14.1V (Vmax - 0.4V)
- Supercap deve scaricarsi naturalmente fino a 13.5V (Vmin)
- Gap: 0.6V di isteresi
- **Tempo necessario**: Può richiedere 10-20 minuti senza carico esterno

**Watchdog Problematico**:
- Timeout: 3 minuti senza progressi
- Mantenimento nautico: Normale che non ci siano progressi per 15+ minuti
- **Risultato**: Watchdog si attiva erroneamente

## **ANALISI FISICA SUPERCONDENSATORI**

### **CALCOLO AUTOSCARICA REALE**

**CONFIGURAZIONE SISTEMA**:
- 5 supercap da 3500F in serie
- Capacità equivalente: C_tot = 3500F / 5 = **700F**
- Gap di lavoro: 14.1V → 13.5V (0.6V)

**CALCOLO TEMPO AUTOSCARICA**:
```
Formula: V(t) = V₀ × e^(-t/RC)
Con R_perdite ≈ 10kΩ (stima conservativa)
τ = RC = 10,000Ω × 700F = 7,000,000s ≈ 81 giorni

Tempo per 14.1V → 13.5V:
t = -τ × ln(13.5/14.1) ≈ 286,000s ≈ 79 ore ≈ 3.3 giorni
```

**CONCLUSIONE**: L'autoscarica naturale richiede **GIORNI**, non minuti!

### **FIX #3: DISABILITAZIONE WATCHDOG DURANTE MANTENIMENTO**

**File**: `src/hardware/supercap_charger.cpp` linea ~248

```cpp
// *** CONTROLLO WATCHDOG ANTI-LOOP ***
// ESCLUSIONE MANTENIMENTO: Durante mantenimento nautico l'autoscarica è normale
bool skip_watchdog = (_status.state == CHARGER_MAINTAINING);
if (skip_watchdog) {
    // Log periodico per spiegare perché watchdog è disabilitato
    static unsigned long last_watchdog_skip_log = 0;
    if (millis() - last_watchdog_skip_log > 60000) { // Ogni minuto
        debugLog("🕐 WATCHDOG DISABILITATO durante mantenimento (autoscarica naturale può richiedere ore/giorni)");
        last_watchdog_skip_log = millis();
    }
} else if (!checkChargerWatchdog()) {
    // Watchdog ha fatto reset - esci immediatamente
    return;
}
```

## **SOLUZIONI IMPLEMENTATE**

### **FIX #1: Correzione Logica Riattivazione**

**File**: `src/hardware/supercap_charger.cpp` linea ~2812

```cpp
// DOPO (CORRETTO)
// *** FIX CRITICO: USA VMIN INVECE DI TARGET-0.5V ***
if (current_voltage <= _config.activation_voltage) {  // 13.5V (Vmin)
    Serial.println("🔄 RIAVVIO AUTOMATICO CARICA DOPO RESET WATCHDOG");
    Serial.println("   Tensione: " + String(current_voltage, 3) + "V <= Vmin: " + String(_config.activation_voltage, 3) + "V");
    startCharging();
} else {
    Serial.println("🔄 NO RIAVVIO: Tensione " + String(current_voltage, 3) + "V > Vmin " + String(_config.activation_voltage, 3) + "V");
    Serial.println("   ⏳ Attesa naturale fino al raggiungimento di Vmin");
}
```

### **FIX #2: Aumento Timeout Watchdog**

**File**: `src/hardware/supercap_charger.h` linea 367

```cpp
// PRIMA
static const unsigned long WATCHDOG_VOLTAGE_TIMEOUT = 180000;   // 3 minuti

// DOPO
static const unsigned long WATCHDOG_VOLTAGE_TIMEOUT = 900000;   // 15 minuti
```

### **FIX #3: Disabilitazione Watchdog Durante Mantenimento**

**File**: `src/hardware/supercap_charger.cpp` linea ~248

```cpp
// *** CONTROLLO WATCHDOG ANTI-LOOP ***
// ESCLUSIONE MANTENIMENTO: Durante mantenimento nautico l'autoscarica è normale
bool skip_watchdog = (_status.state == CHARGER_MAINTAINING);
if (skip_watchdog) {
    // Log periodico per spiegare perché watchdog è disabilitato
    static unsigned long last_watchdog_skip_log = 0;
    if (millis() - last_watchdog_skip_log > 60000) { // Ogni minuto
        debugLog("🕐 WATCHDOG DISABILITATO durante mantenimento (autoscarica naturale può richiedere ore/giorni)");
        last_watchdog_skip_log = millis();
    }
} else if (!checkChargerWatchdog()) {
    // Watchdog ha fatto reset - esci immediatamente
    return;
}
```

## **RISULTATI ATTESI**

### **Comportamento Corretto Post-Fix**

1. **✅ Trucco nautico si attiva** a 14.1V (Vmax - 0.4V)
2. **✅ Va in mantenimento** e disconnette tutte le fonti
3. **✅ Attesa naturale** per 10-15 minuti senza interventi
4. **✅ Watchdog NON si attiva** (timeout aumentato a 15 minuti)
5. **✅ Riattivazione SOLO quando** tensione <= 13.5V (Vmin reale)

### **Vantaggi del Fix**

1. **🎯 Logica Corretta**: Usa Vmin invece di target-0.5V
2. **⏰ Timing Appropriato**: 15 minuti + disabilitazione watchdog
3. **🚢 Trucco Nautico Funzionale**: Completamento anticipato efficace
4. **⚡ Efficienza Massima**: DC/DC spento per giorni se necessario
5. **🔧 Debug Migliorato**: Log chiari per troubleshooting
6. **🕐 Watchdog Intelligente**: Attivo solo quando necessario

## **VERIFICA DEL FIX**

### **Test da Eseguire**

1. **Carica fino al trucco nautico** (14.1V)
2. **Verifica mantenimento** senza watchdog per 15+ minuti
3. **Conferma riattivazione** solo a Vmin reale (13.5V)
4. **Monitoraggio log** per conferma logica corretta

### **Log Attesi**

**Durante mantenimento (normale)**:
```
💤 MANTENIMENTO PASSIVO NAUTICO: 14.0XXV/14.1V (trucco)
   Durata passiva: XXXs
   🚢 Target reale non raggiunto: 14.5V (intenzionale)
```

**Riattivazione corretta**:
```
🔄 RIATTIVAZIONE: Tensione scesa a Vmin 13.500V <= 13.500V
🚢 CICLO NAUTICO: Inizio nuovo ciclo di carica fino al target anticipato
```

**Watchdog disabilitato durante mantenimento**:
```
🕐 WATCHDOG DISABILITATO durante mantenimento (autoscarica naturale può richiedere ore/giorni)
```

**Se watchdog necessario**:
```
🔄 NO RIAVVIO: Tensione 13.943V > Vmin 13.500V
   ⏳ Attesa naturale fino al raggiungimento di Vmin
```

## **IMPATTO SUL SISTEMA**

### **Before (Bug)**
- ❌ Riattivazione prematura a ~14.0V
- ❌ Watchdog troppo aggressivo (3min)
- ❌ Trucco nautico inefficace
- ❌ Cicli di ricarica inefficienti

### **After (Fix)**
- ✅ Riattivazione corretta a 13.5V (Vmin)
- ✅ Watchdog appropriato (15min)
- ✅ Trucco nautico completamente funzionale
- ✅ Efficienza massima con scarica naturale appropriata

## **NOTE TECNICHE**

- **Isteresi corretta**: 14.1V → 13.5V (0.6V gap)
- **Tempo scarica naturale**: 10-20 minuti tipico
- **Watchdog safety**: Ancora presente per veri problemi
- **Compatibilità**: Mantiene tutte le altre funzionalità

---
**Data**: 2024-12-XX  
**Versione**: v2.1.X  
**Priorità**: CRITICA - Fix fondamentale per logica nautica 