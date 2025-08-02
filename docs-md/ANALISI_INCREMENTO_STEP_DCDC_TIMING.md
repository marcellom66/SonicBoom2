# ANALISI COMPLETA: INCREMENTO STEP DC/DC - TIMING E LOGICA

## ⏰ **TIMING DELL'INCREMENTO**

### **Intervallo Base:**
```cpp
const unsigned long CONTINUOUS_CHECK_INTERVAL = 4000; // 4 secondi
```

**Il sistema controlla OGNI 4 SECONDI** se fare un incremento, ma **l'incremento avviene solo se necessario**.

### **Sequenza Temporale:**
1. **DC/DC si attiva** → `charge_session_start = current_time`
2. **Primi 4 secondi**: Sistema monitora **senza incrementi** (carica continua)
3. **Dopo 4 secondi**: Primo controllo possibile per incremento
4. **Ogni 4 secondi successivi**: Controllo incremento se necessario
5. **All'incremento**: `charge_session_start = current_time` (reset timer)

## 📊 **LOGICA DI INCREMENTO INTELLIGENTE**

### **Step 1: Controllo Gap DC/DC-Supercap**

Il sistema prima analizza il **gap** (differenza tra tensione DC/DC e supercap):

```cpp
float dcdc_voltage = _status.converter_voltage;        // Es: 14.0V
float continuous_voltage = _status.supercap_voltage;   // Es: 13.4V  
float supercap_to_dcdc_gap = dcdc_voltage - continuous_voltage; // 600mV
```

### **Step 2: Classificazione Gap e Azione**

| **Gap** | **Classificazione** | **Azione** | **Incremento** |
|---------|-------------------|------------|----------------|
| **> 4000mV** | 🚨 **CRITICO** | STOP assoluto | **Nessuno** |
| **> 2000mV** | 🚨 **ECCESSIVO** | Riduce DC/DC | **Negativo** (correzione) |
| **> 1200mV** | ⚠️ **ALTO** | Incremento ridotto | **100mV** |
| **800-1200mV** | 📊 **INTERMEDIO** | Incremento controllato | **150mV** |
| **≤ 800mV** | ✅ **OTTIMALE** | Incremento normale | **200mV** |

### **Step 3: Calcolo Incremento Intelligente**

```cpp
float voltage_increment;

if (supercap_to_dcdc_gap > 1.2f) {
    voltage_increment = 0.1f; // 100mV (gap alto)
} else if (supercap_to_dcdc_gap <= 0.8f) {
    voltage_increment = 0.2f; // 200mV (gap ottimale)  
} else {
    voltage_increment = 0.15f; // 150mV (gap intermedio)
}
```

## 🎯 **STRATEGIA INCREMENTO**

### **Base di Calcolo:**
```cpp
float base_voltage = max(_status.converter_voltage, continuous_voltage + 0.1f);
float new_dcdc_voltage = base_voltage + voltage_increment;
```

**Logica**: Incrementa sempre dal valore **più alto** tra:
- Tensione DC/DC attuale
- Tensione supercap + 100mV (per mantenere controllo)

### **Esempio Pratico:**
```
Supercap: 13.4V, DC/DC: 14.0V, Gap: 600mV (ottimale)
→ base_voltage = max(14.0V, 13.5V) = 14.0V
→ new_dcdc_voltage = 14.0V + 0.2V = 14.2V
→ Nuovo gap: 14.2V - 13.4V = 800mV
```

## 🛡️ **CONTROLLI DI SICUREZZA**

### **Limiti Applicati (in ordine):**

1. **Limite Nautico + Gap:**
   ```cpp
   float max_voltage = (target_voltage - 0.45f) + 0.6f; // 14.35V + 600mV = 14.95V
   ```

2. **Limite Assoluto:**
   ```cpp
   float absolute_safety_limit = target_voltage + 0.1f; // 14.8V + 100mV = 14.9V
   ```

3. **Limite Minimo:**
   ```cpp
   float min_voltage = continuous_voltage + 0.001f * target_voltage; // Supercap + 0.1%
   ```

## ⚡ **APPLICAZIONE INCREMENTO**

### **Chiamata Finale:**
```cpp
bool update_result = updateDCDCVoltageGradually(new_dcdc_voltage);
if (update_result) {
    charge_session_start = current_time; // Reset timer per prossimo ciclo
}
```

### **Reset Timer:**
**IMPORTANTE**: Il timer viene resettato **solo dopo incremento riuscito**, quindi:
- **Incremento fallito**: Riprova dopo 4 secondi
- **Incremento riuscito**: Nuovo ciclo di 4 secondi

## 📈 **PROGRESSIONE ESEMPIO**

### **Scenario Tipico (Gap Ottimale):**
```
T=0s:    13.5V → 13.7V (DC/DC attivato)
T=4s:    13.7V → 13.9V (+200mV, gap OK)
T=8s:    13.9V → 14.1V (+200mV, gap OK) 
T=12s:   14.1V → 14.3V (+200mV, gap OK)
T=16s:   STOP (target nautico 14.35V raggiunto)
```

### **Scenario Gap Alto:**
```
T=0s:    13.5V → 14.0V (DC/DC attivato, gap 500mV)
T=4s:    13.6V → 14.1V (+100mV, gap alto)
T=8s:    13.8V → 14.2V (+100mV, gap ancora alto)
T=12s:   14.0V → 14.3V (+100mV, gap migliorato)
T=16s:   14.2V → 14.4V (+150mV, gap ottimale)
```

## 🔧 **FUNZIONI CORRELATE**

### **Funzione Principale:**
- `handleChargingDCProgressiveState()`: Orchestrazione completa

### **Funzioni di Supporto:**
- `getSupercapVoltageForDecision(FINE_TUNING)`: Lettura tensione continua
- `calculateProgressiveCurrent()`: Corrente adattiva per gap
- `updateDCDCVoltageGradually()`: Applicazione fisica incremento

## 📋 **RIASSUNTO CARATTERISTICHE**

| **Aspetto** | **Valore** | **Note** |
|-------------|------------|----------|
| **Intervallo controllo** | 4 secondi | Fisso, evita oscillazioni |
| **Incremento standard** | 200mV | Per gap ottimale ≤800mV |
| **Incremento ridotto** | 100mV | Per gap alto >1200mV |
| **Incremento controllato** | 150mV | Per gap intermedio |
| **Reset timer** | Solo dopo successo | Garantisce progressione |
| **Controllo continuo** | ✅ | Carica **mai** interrotta |
| **Gap management** | Multi-livello | Previene sovrashoot |

## 💡 **VANTAGGI SISTEMA**

1. **⚡ Carica continua**: DC/DC **mai spento** durante progressione
2. **🎯 Incremento intelligente**: Adatta step in base al gap 
3. **🛡️ Sicurezza multi-livello**: 4 controlli di limite
4. **📊 Feedback tempo reale**: Lettura tensione **sotto carico**
5. **🚀 Progressione garantita**: Timer reset solo dopo successo
6. **🔄 Auto-correzione**: Riduce DC/DC se gap eccessivo

**Il sistema è progettato per una carica CONTINUA, SICURA e PROGRESSIVA verso il target nautico (14.35V).** 