# 🚢⚡ SISTEMA PROTEZIONE AVVIAMENTO MOTORE

## 📋 **PANORAMICA**

Il sistema di protezione avviamento motore è progettato per **proteggere automaticamente** il sistema di ricarica supercondensatori durante l'avviamento del motore nautico, evitando conflitti elettrici e possibili danni.

## ⚡ **PROBLEMA RISOLTO**

### **Scenario Critico:**
- **Motorino avviamento**: Richiede 200-800A per 2-5 secondi
- **Caduta tensione**: Supercap da 12V → 8-10V rapidamente  
- **Conflitto**: DC/DC cerca di "combattere" contro motorino
- **Rischio**: Danni al convertitore, interferenze avviamento

### **Soluzione Implementata:**
- **Rilevamento automatico** tramite ADC4 (GPIO4)
- **Spegnimento immediato** di tutte le fonti (DC/DC, Batteria, Solare)
- **Riattivazione intelligente** dopo delay di sicurezza
- **Protezioni multiple** contro falsi positivi

## 🔌 **COLLEGAMENTO HARDWARE**

```
ADC4 (GPIO4) ←→ Segnale chiave avviamento (12V quando attiva)
```

**Tipi di impianto supportati:**
- **Tipo A**: Impulso avviamento (12V solo durante start)
- **Tipo B**: Posizione mantenuta (12V in ON e START)

## ⚙️ **CONFIGURAZIONE**

### **Parametri Principali:**
- **Soglia START**: 8.0V (rilevamento avviamento)
- **Soglia STOP**: 2.0V (fine avviamento)  
- **Delay riattivazione**: 10 secondi
- **Timeout sicurezza**: 5 minuti

### **Comandi di Configurazione:**
```bash
# Attiva protezione
engine_protection on

# Configura soglie (start_V stop_V)
engine_thresholds 8.0 2.0

# Imposta delay riattivazione (secondi)
engine_delay 15

# Verifica stato
engine_protection status
```

## 🔍 **COMANDI DI TEST**

### **Test Hardware:**
```bash
# Verifica hardware e monitoraggio tensione
engine_protection test
```

### **Simulazione Avviamento:**
```bash
# Simula avviamento per test (richiede conferma)
engine_simulate_start
```

### **Reset Protezione:**
```bash
# Reset forzato in caso di blocco
engine_protection reset
```

## 📊 **LOGICA DI FUNZIONAMENTO**

### **1. RILEVAMENTO AVVIAMENTO**
```cpp
if (key_voltage > 8.0V && signal_stable_100ms) {
    // AVVIAMENTO RILEVATO
    emergency_disable_all_sources();
    state = CHARGER_ENGINE_PROTECTION;
}
```

### **2. PROTEZIONE ATTIVA**
- ✅ **DC/DC**: OFF (GPIO LOW)
- ✅ **Batteria**: OFF (GPIO LOW)  
- ✅ **Solare**: OFF (GPIO HIGH - logica inversa)
- 🔄 **Controllo continuo**: Ogni 500ms

### **3. RILEVAMENTO FINE AVVIAMENTO**
```cpp
if (key_voltage < 2.0V) {
    // FINE AVVIAMENTO
    start_delay_timer(10_seconds);
}
```

### **4. RIATTIVAZIONE INTELLIGENTE**
```cpp
if (delay_completed) {
    if (supercap_voltage < activation_voltage) {
        restart_charging(); // Ricarica necessaria
    } else if (supercap_voltage < target_voltage) {
        partial_charging(); // Ricarica parziale
    } else {
        standby_mode(); // Solo monitoraggio
    }
}
```

## 🛡️ **PROTEZIONI DI SICUREZZA**

### **Anti-Rumore:**
- Segnale deve essere **stabile per 100ms**
- Filtro variazioni < 0.5V

### **Timeout Sicurezza:**
- **5 minuti** massimo in protezione
- Reset automatico se bloccato

### **Validazione Hardware:**
- Test lettura ADC4 (range 0-20V)
- Verifica GPIO controllo fonti
- Diagnostica completa

### **Controllo Continuo:**
- Verifica GPIO ogni 500ms
- Forzatura spegnimento se necessario
- Log eventi con timestamp

## 📈 **SCENARI OPERATIVI**

### **Scenario 1: Avviamento Normale**
```
1. Chiave girata → ADC4: 0V → 12V
2. Protezione attivata → Tutte fonti OFF
3. Motore avviato → ADC4: 12V → 0V  
4. Delay 10s → Riattivazione intelligente
```

### **Scenario 2: Avviamento Difficile**
```
1. Chiave girata → Protezione attiva
2. Tentativo fallito → Chiave rilasciata
3. Nuovo tentativo → Protezione riattiva
4. Motore avviato → Riattivazione normale
```

### **Scenario 3: Motore in Moto**
```
1. Chiave in posizione ON → 12V costante
2. Sistema rileva: tensione alta + corrente bassa
3. Modalità normale → Nessuna protezione
```

## 🔧 **TROUBLESHOOTING**

### **Problema: Protezione non si attiva**
```bash
# Verifica hardware
engine_protection test

# Controlla soglie
engine_protection status

# Abbassa soglia se necessario
engine_thresholds 6.0 1.0
```

### **Problema: Protezione sempre attiva**
```bash
# Verifica tensione chiave
engine_protection test

# Reset forzato
engine_protection reset

# Alza soglia stop
engine_thresholds 8.0 3.0
```

### **Problema: Riattivazione troppo veloce**
```bash
# Aumenta delay
engine_delay 20

# Verifica stato post-avviamento
charge status
```

## 📋 **CHECKLIST INSTALLAZIONE**

### **Hardware:**
- [ ] ADC4 (GPIO4) collegato a segnale chiave
- [ ] Segnale 12V quando chiave in START
- [ ] Massa comune tra ESP32 e impianto
- [ ] Protezione sovratensione su ADC4

### **Software:**
- [ ] Protezione abilitata: `engine_protection on`
- [ ] Soglie configurate per il tuo impianto
- [ ] Test hardware superato: `engine_protection test`
- [ ] Simulazione funzionante: `engine_simulate_start`

### **Test Finale:**
- [ ] Avviamento reale con monitoraggio seriale
- [ ] Verifica spegnimento fonti durante start
- [ ] Controllo riattivazione dopo delay
- [ ] Test con motore già acceso

## 🚨 **AVVERTENZE SICUREZZA**

⚠️ **IMPORTANTE**: 
- La protezione è **ATTIVA DI DEFAULT**
- Non disattivare mai senza motivo valido
- Testare sempre prima dell'uso reale
- Monitorare i log durante i primi avviamenti

🔧 **MANUTENZIONE**:
- Verificare periodicamente con `engine_protection test`
- Controllare log per eventi anomali
- Aggiornare soglie se cambiano caratteristiche motore

## 📞 **SUPPORTO**

Per problemi o domande:
1. Eseguire `engine_protection status`
2. Salvare log completo dell'avviamento
3. Verificare collegamenti hardware
4. Contattare supporto tecnico con dati raccolti 