# ⚙️ Configurazione Parametri Supercap - Interfaccia Web SonicBoom

## 📋 Panoramica

È stata aggiunta una **sezione di configurazione parametri** nella pagina web di SonicBoom, simile al settaggio del display LCD con i tasti. Questa interfaccia permette di visualizzare e modificare i parametri operativi del sistema di ricarica supercondensatori in modo semplice e sicuro.

## ✨ Caratteristiche Principali

### 🎨 **Interfaccia Utente**
- **Posizione**: In fondo alla pagina web, prima del footer
- **Design**: Card dedicata con layout responsive
- **Campi input**: Numerici con validazione automatica
- **Feedback visivo**: Messaggi di stato colorati in tempo reale

### 📊 **Parametri Configurabili**

#### 1. **Tensione Minima (V)**
- **Range**: 8.0 - 16.0V
- **Step**: 0.1V
- **Funzione**: Tensione di riattivazione del sistema
- **Default**: 10.0V

#### 2. **Tensione Massima (V)**
- **Range**: 10.0 - 16.0V  
- **Step**: 0.1V
- **Funzione**: Tensione di spegnimento/completamento carica
- **Default**: 12.6V

#### 3. **Corrente Massima (A)**
- **Range**: 1.0 - 25.0A
- **Step**: 0.1A
- **Funzione**: Limite massimo corrente di carica
- **Default**: 5.0A

#### 4. **Capacità (F)**
- **Range**: 1000 - 10000F
- **Step**: 100F
- **Funzione**: Capacità totale supercondensatori
- **Default**: 4000F

## 🔧 Funzionalità Disponibili

### 📥 **Carica Attuali**
```
Pulsante: 📥 Carica Attuali
Funzione: Legge i parametri attualmente configurati nel sistema
Endpoint: GET /api/charger/config
```

### 💾 **Salva Parametri**
```
Pulsante: 💾 Salva Parametri
Funzione: Salva i nuovi parametri nel sistema e in EEPROM
Endpoint: POST /api/charger/config
Validazione: Client-side e server-side
```

### 🔄 **Reset Default**
```
Pulsante: 🔄 Reset Default
Funzione: Ripristina i valori di default nei campi
Valori: Min=10.0V, Max=12.6V, Corrente=5.0A, Capacità=4000F
```

## 🛡️ Sicurezza e Validazione

### ✅ **Validazione Client-Side**
- Controllo range valori in tempo reale
- Verifica logica (min < max)
- Feedback immediato all'utente

### 🔒 **Validazione Server-Side**
- Doppio controllo parametri
- Protezione contro valori pericolosi
- Log dettagliati per debugging

### 💾 **Persistenza Dati**
- Salvataggio automatico in EEPROM
- Caricamento all'avvio del sistema
- Backup dei parametri precedenti

## 🌐 API Endpoints

### **GET /api/charger/config**
```json
{
  "enabled": true,
  "min_voltage": 10.0,
  "max_voltage": 12.6,
  "max_current": 5.0,
  "capacitance": 4000.0,
  "config_number": 1
}
```

### **POST /api/charger/config**
```json
// Request
{
  "min_voltage": 10.0,
  "max_voltage": 12.6,
  "max_current": 5.0,
  "capacitance": 4000.0
}

// Response (Success)
{
  "success": true,
  "message": "Parametri aggiornati con successo"
}

// Response (Error)
{
  "error": "Tensione min deve essere < tensione max"
}
```

## 🎯 Stati di Feedback

### 🟢 **Successo**
- `✅ Parametri caricati (Config 1)`
- `✅ Parametri salvati con successo!`

### 🟡 **Avvertimento**
- `⚠️ Sistema non disponibile`
- `🔄 Valori di default ripristinati`

### 🔴 **Errore**
- `❌ Errore caricamento parametri`
- `❌ Tensione min fuori range (8-16V)`
- `❌ Errore di comunicazione`

### 🔵 **Processo**
- `🔄 Caricamento parametri...`
- `💾 Salvataggio in corso...`

## 🔄 Integrazione Sistema

### **Backend Integration**
```cpp
// Funzioni principali
String getConfigParametersJSON();
bool updateConfigParameters(float min_v, float max_v, float max_i, float cap);

// Metodo SupercapCharger utilizzato
bool updateSupercapParameters(float min_voltage, float max_voltage, 
                             float max_current, float capacitance);
```

### **Frontend Integration**
```javascript
// Funzioni principali
async function loadCurrentConfig();
async function saveConfig();
function resetToDefaults();
function updateConfigStatus(message, color);
```

## 🚀 Vantaggi

### ✅ **Per l'Utente**
- **Semplicità**: Interfaccia intuitiva come il display LCD
- **Sicurezza**: Validazione multipla e feedback immediato
- **Flessibilità**: Modifica parametri senza ricompilazione
- **Persistenza**: Configurazioni salvate permanentemente

### ✅ **Per il Sistema**
- **Efficienza**: Parsing JSON ottimizzato senza librerie pesanti
- **Stabilità**: Non blocca il sistema durante le operazioni
- **Logging**: Tracciabilità completa delle modifiche
- **Compatibilità**: Integrazione seamless con sistema esistente

## 📝 Note Tecniche

### **Ottimizzazioni Implementate**
- Parsing JSON manuale per ridurre overhead
- Validazione a doppio livello (client + server)
- Gestione errori robusta con timeout
- Feedback visivo non bloccante

### **Limitazioni Attuali**
- Capacitance è informativa (non ancora utilizzata nel calcolo)
- Configurazione cliente (1/2) rimane separata
- Alcuni parametri avanzati non esposti via web

### **Sviluppi Futuri**
- Integrazione completa parametro capacitance
- Configurazioni multiple salvabili
- Import/export configurazioni
- Grafici storici parametri

---

## 🎉 Conclusione

La nuova interfaccia di configurazione parametri rende SonicBoom ancora più user-friendly, permettendo modifiche rapide e sicure dei parametri operativi direttamente dal browser, mantenendo la semplicità d'uso del display LCD fisico ma con la comodità dell'accesso remoto. 