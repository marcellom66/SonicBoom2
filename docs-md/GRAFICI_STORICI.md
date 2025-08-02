# Sistema di Grafici Storici Scorrevoli - SonicBoom

## Panoramica

Il sistema SonicBoom è stato esteso con un sistema avanzato di **grafici storici scorrevoli** che consente di visualizzare l'andamento in tempo reale di:

- **Tensione della batteria** (V) - Verde
- **Corrente** (A) - Arancione  
- **Tensione del pannello solare** (V) - Blu
- **Temperature** dei sensori (°C) - Rosso

### 🎯 **Nuove Funzionalità di Scorrimento**

- ✅ **Scorrimento in tempo reale** con finestra temporale configurabile
- ✅ **Indicatore "ORA"** che mostra la posizione attuale nel tempo
- ✅ **Controlli interattivi** per personalizzare la visualizzazione
- ✅ **Aggiornamento ogni 5 secondi** per fluidità massima
- ✅ **Evidenziazione dell'ultimo valore** con valore numerico

## Architettura

### 1. Raccolta Dati (`HistoryManager`)

**File:** `src/storage/history_manager.h` e `src/storage/history_manager.cpp`

- **Buffer circolari**: Memorizza fino a 2880 punti dati per sensore (24-48 ore di storia)
- **Intervallo di campionamento**: Minimo 30 secondi tra i campioni per ottimizzare la memoria
- **Gestione memoria**: Pre-allocazione della memoria per evitare frammentazione
- **Validazione dati**: Range di validità per ogni tipo di sensore

#### Caratteristiche principali:

```cpp
// Capacità massima
MAX_HISTORY_POINTS = 2880    // 24 ore a 30 sec o 48 ore a 1 min
MAX_TEMP_SENSORS = 4         // Fino a 4 sensori di temperatura  
MIN_INTERVAL_MS = 30000      // 30 secondi tra i campioni
```

### 2. Raccolta Automatica Dati

**File:** `src/core/main.cpp`

I dati vengono raccolti automaticamente nel loop principale:

```cpp
// Nel setup()
historyManager.initialize();

// Nel loop() - ogni 2 secondi per ADC
historyManager.addBatteryVoltage(battVolt);
historyManager.addCurrent(current);
historyManager.addSolarVoltage(panelVolt);

// Nel loop() - ogni 5 secondi per temperature
historyManager.addTemperature(temperatures[i], i);
```

### 3. API Web

**Endpoint:** `/api/history`

**File:** `src/network/web_interface.cpp`

Restituisce i dati storici in formato JSON:

```json
{
  "battery": [[timestamp1, value1], [timestamp2, value2], ...],
  "current": [[timestamp1, value1], [timestamp2, value2], ...], 
  "solar": [[timestamp1, value1], [timestamp2, value2], ...],
  "temperatures": [
    [[timestamp1, value1], [timestamp2, value2], ...],  // Sensore 0
    [[timestamp1, value1], [timestamp2, value2], ...],  // Sensore 1
    // ... altri sensori
  ],
  "timestamp": 123456789,
  "dataPoints": 150
}
```

### 4. Interfaccia Grafica Web

**File:** `src/network/web_interface.cpp`

#### HTML
- 4 canvas HTML5 per i grafici
- Design responsivo con CSS Grid
- Tema scuro ottimizzato per sistemi embedded

#### JavaScript
- Grafici nativi Canvas API (senza librerie esterne)
- Aggiornamento automatico ogni 30 secondi
- Gestione errori robusta
- Scale dinamiche basate sui dati

## Utilizzo

### Accesso ai Grafici

1. Connettiti al WiFi del dispositivo SonicBoom
2. Naviga su `http://192.168.4.1`
3. I grafici storici sono visibili nella sezione "📊 Grafici Storici"

### 🎛️ **Controlli Interattivi**

#### Finestra Temporale
- **5 minuti**: Vista ravvicinata per analisi dettagliate
- **15 minuti**: Visualizzazione di breve termine
- **30 minuti**: Impostazione predefinita (consigliata)
- **1 ora**: Vista estesa per trend più lunghi
- **2 ore**: Analisi di medio termine
- **6 ore**: Vista panoramica di lungo termine

#### Auto-scorrimento
- **ON**: I grafici si aggiornano automaticamente ogni 5 secondi
- **OFF**: I grafici rimangono statici per analisi dettagliate

#### Aggiornamento Manuale
- **🔄 Aggiorna**: Forza l'aggiornamento immediato dei dati

### Funzionalità

- **Visualizzazione in tempo reale**: I valori attuali si aggiornano ogni 3 secondi
- **Grafici scorrevoli**: I dati scorrono da destra a sinistra con aggiornamento ogni 5 secondi
- **Auto-scala dinamica**: Gli assi Y si adattano automaticamente al range dei dati
- **Indicatore temporale**: Linea rossa tratteggiata mostra la posizione "ORA"
- **Ultimo valore**: Evidenziato con cerchio grande e valore numerico
- **Griglia temporale**: Linee verticali ogni 5 minuti con etichette orario
- **Persistenza**: I dati rimangono in memoria fino al riavvio del dispositivo

## Caratteristiche Tecniche

### Ottimizzazioni per ESP32-C6

- **Memoria efficiente**: Buffer circolari per limitare l'uso di RAM
- **CPU ottimizzato**: Rendering Canvas nativo senza librerie pesanti per scorrimento fluido
- **Networking**: JSON compatto con limitazione a 100 punti per richiesta
- **Intervalli intelligenti**: Aggiornamento ogni 5 secondi per effetto scorrimento fluido
- **Gestione finestra temporale**: Solo i dati nella finestra attiva vengono renderizzati
- **Cache intelligente**: I grafici si aggiornano solo quando auto-scroll è attivo

### Limiti e Configurazioni

```cpp
// Configurazioni modificabili in history_manager.h
MAX_HISTORY_POINTS = 2880;    // Punti massimi per sensore
MIN_INTERVAL_MS = 30000;      // Intervallo minimo tra campioni
MAX_TEMP_SENSORS = 4;         // Numero massimo sensori temperatura

// Range di validità (modificabili in history_manager.cpp)
Batteria: 0-50V
Corrente: -100A to +100A  
Pannello solare: 0-50V
Temperature: -50°C to +150°C
```

## Estensibilità

### Aggiungere nuovi sensori

1. **Estendere HistoryManager**:
   ```cpp
   // In history_manager.h
   void addNewSensorData(float value);
   std::vector<DataPoint> getNewSensorHistory(size_t maxPoints = 0);
   
   // In history_manager.cpp  
   std::vector<DataPoint> newSensorHistory;
   size_t newSensorIndex;
   unsigned long lastNewSensorTime;
   ```

2. **Aggiornare JSON output**:
   ```cpp
   // In getHistoryJSON()
   JsonArray newSensorArray = doc.createNestedArray("newSensor");
   ```

3. **Aggiungere canvas HTML**:
   ```html
   <canvas id="newSensorChart" class="chart-canvas"></canvas>
   ```

4. **Estendere JavaScript**:
   ```javascript
   // In chartConfigs array
   {
       id: 'newSensorChart',
       label: 'Nuovo Sensore',
       color: '#6b46c1',
       yTitle: 'Unità di misura'
   }
   ```

### Modificare intervalli di aggiornamento

```cpp
// In main.cpp loop()
ADC_SAMPLE_MS = 2000;     // Frequenza lettura ADC
TEMP_SAMPLE_MS = 5000;    // Frequenza lettura temperature

// In web_interface.cpp JavaScript
setInterval(updateSensorValues, 3000);  // Aggiornamento valori real-time
setInterval(loadHistoryData, 5000);     // Aggiornamento grafici scorrevoli

// Variabili finestra temporale
let timeWindow = 30;      // Finestra temporale in minuti (configurabile)
let autoScroll = true;    // Controllo auto-scorrimento
```

### Personalizzare finestre temporali

```javascript
// Aggiungere nuove opzioni di finestra temporale
<option value="10">10 minuti</option>
<option value="720">12 ore</option>
<option value="1440">24 ore</option>

// Modificare finestra predefinita
let timeWindow = 60; // 1 ora invece di 30 minuti
```

## Risoluzione Problemi

### Grafici vuoti
- Verificare che i sensori stiano fornendo dati validi
- Controllare i log seriali per errori nel HistoryManager
- Verificare che l'endpoint `/api/history` restituisca dati

### Performance lente
- Ridurre `MAX_HISTORY_POINTS` per usare meno memoria
- Aumentare `MIN_INTERVAL_MS` per campionamenti meno frequenti
- Ridurre il numero di punti restituiti nell'API (attualmente 100)

### Memoria insufficiente
- Ridurre `MAX_HISTORY_POINTS` 
- Limitare il numero di sensori di temperatura attivi
- Monitorare l'uso di memoria con `ESP.getFreeHeap()`

## Monitoring

Comandi seriali utili per il debug:

```
status          - Mostra stato generale del sistema
help           - Lista tutti i comandi disponibili
debug_current  - Debug del sensore di corrente
```

I log seriali mostrano:
- Inizializzazione HistoryManager
- Numero di punti dati memorizzati
- Errori nella raccolta o generazione JSON
- Richieste API per dati storici 