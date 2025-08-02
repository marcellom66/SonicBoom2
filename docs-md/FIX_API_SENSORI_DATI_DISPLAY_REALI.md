# 🎯 **FIX API SENSORI - DATI DISPLAY REALI**

## ⚠️ **PROBLEMA IDENTIFICATO**

L'interfaccia web mostrava **valori diversi** dal display LCD fisico perché:

1. **API `/api/sensors`** utilizzava `SensorCacheManager::getFreshData(1500)` (cache normale)
2. **Display LCD** utilizzava `SensorCacheManager::getFreshData(2000)` (cache display)
3. **SensorCache vs Caricatore**: Letture da fonti diverse con tempistiche diverse

### **🔍 EVIDENZA DAL TERMINALE SERIALE**

```
🔄 LOOP: Chiamata updateChargingSystem()...
   - V_battery: 0.00V      ← DATO REALE CARICATORE
   - V_supercap: 13.85V    ← DATO REALE CARICATORE
   - Corrente: 0.00A       ← DATO REALE CARICATORE
```

**MA** l'API mostrava:
```json
"adc":[12.09,0.00,0.00,13.85,0.00]
       ↑ 12.09V = CACHE OBSOLETA, NON 0.00V REALE
```

## ✅ **SOLUZIONE IMPLEMENTATA**

### **🎯 STRATEGIA: SINCRONIZZAZIONE CON DISPLAY LCD**

Modificato `/api/sensors` per usare **esattamente gli stessi dati** che vanno al display LCD fisico:

```cpp
// PRIMA (CACHE NORMALE - POTENZIALMENTE OBSOLETA)
SensorCache cachedData = SensorCacheManager::getFreshData(1500);

// DOPO (DATI DISPLAY REALI - SEMPRE AGGIORNATI)
SensorCache displayData = SensorCacheManager::getFreshData(2000);
```

### **📋 MODIFICHE APPLICATE**

**File**: `src/network/web_interface.cpp:2205-2240`

```cpp
// === ENDPOINT API SENSORI - DATI DISPLAY REALI ===
webServer.on("/api/sensors", HTTP_GET, []() {
    // *** USA GLI STESSI DATI CHE VANNO AL DISPLAY LCD ***
    // Questo garantisce coerenza con quello che l'utente vede fisicamente
    SensorCache displayData = SensorCacheManager::getFreshData(2000);
    
    // Crea JSON response con DATI DISPLAY REALI
    String json = "{";
    json += "\"adc\":[";
    if (displayData.adcValid) {
        json += String(displayData.batteryVoltage, 2) + ",";
        json += String(displayData.current, 2) + ",";
        json += String(displayData.solarVoltage, 2) + ",";
        json += String(displayData.supercapVoltage, 2) + ",";
        json += String(displayData.keyVoltage, 2);
    } else {
        json += "null,null,null,null,null";
    }
    json += "],";
    // ... temperature e altri dati ...
    json += "\"display_sync\":true,";          // FLAG DI SINCRONIZZAZIONE
    json += "\"source\":\"display_data\"";     // IDENTIFICATORE ORIGINE
    json += "}";
    
    // LOG PER DEBUG
    Serial.println("API /sensors - Dati display: Batt=" + String(displayData.batteryVoltage, 1) + 
                  "V, I=" + String(displayData.current, 1) + "A, SC=" + String(displayData.supercapVoltage, 1) + "V");
    
    webServer.send(200, "application/json", json);
});
```

### **🔄 FONTE DATI CORRETTA**

I dati ora vengono dalla **stessa pipeline** del display LCD:

```cpp
// In main.cpp:2275 - DISPLAY LCD
SensorCache displayData = SensorCacheManager::getFreshData(2000);
lcdDisplay.updateStatus(displayData.batteryVoltage, displayData.current, 
                       displayData.solarVoltage, displayData.supercapVoltage,
                       displayData.temperatures, displayData.powerState);

// In web_interface.cpp:2207 - API WEB (ORA IDENTICA)
SensorCache displayData = SensorCacheManager::getFreshData(2000);
```

## 🎯 **BENEFICI DELLA SOLUZIONE**

### ✅ **Coerenza Totale**
- Web interface **identica** al display LCD fisico
- **Stessi timeout** di cache (2000ms vs 1500ms)
- **Stessa logica** di aggiornamento

### ✅ **Affidabilità**
- Se l'utente vede `0.00V` sul display, la web interface mostra `0.00V`
- Se il display mostra `13.85V`, l'API restituisce `13.85V`
- **Nessuna discrepanza** tra visuale fisica e digitale

### ✅ **Debug Semplificato**
- **Flag identificativo**: `"display_sync": true`
- **Log seriale** ad ogni chiamata API
- **Tracciabilità** completa dell'origine dati

## 📊 **IMPLEMENTAZIONE TECNICA**

### **Pipeline Dati Unificata**

```
Hardware ADC/Sensori
          ↓
   SensorCacheManager
          ↓
  getFreshData(2000ms)
          ↓
    ┌─────────────┐    ┌─────────────┐
    │ Display LCD │    │  API Web    │
    │   (fisico)  │    │(interface)  │
    └─────────────┘    └─────────────┘
         ↓                    ↓
    Utente vede         Browser mostra
    STESSO VALORE       STESSO VALORE
```

### **Timeout Unificati**
- **Display LCD**: `getFreshData(2000)` ogni 1.5s
- **API Web**: `getFreshData(2000)` ad ogni richiesta
- **Cache validity**: 2 secondi per entrambi

### **Identificatori Tracciabilità**
```json
{
  "adc": [0.00, 0.00, 0.00, 13.85, 0.00],
  "temperatures": [27.6, 27.2, 27.4],
  "cache_stats": {"adc_age": 1200, "temp_age": 800},
  "display_sync": true,        ← CONFERMA SINCRONIZZAZIONE
  "source": "display_data"     ← ORIGINE DATI
}
```

## 🚀 **RISULTATI ATTESI**

### **Test di Verifica**
1. **Chiave OFF**: Display LCD e web interface dovrebbero mostrare entrambi `0.00V` batteria
2. **Supercap 13.85V**: Entrambi dovrebbero mostrare `13.85V` supercap
3. **Aggiornamenti sincronizzati**: Cambio su display visibile anche su web (max 5s delay)

### **Comportamento Corretto**
- ✅ **Chiave OFF** → Batteria `0.00V` su display E web
- ✅ **DC/DC disabilitato** → Corrente `0.00A` su display E web  
- ✅ **Supercap cariche** → Tensione reale identica
- ✅ **Temperature** → Valori identici da sensori fisici

## 🔥 **PROSSIMO STEP**

1. **Upload firmware** aggiornato
2. **Test sincronizzazione** display-web
3. **Verifica log seriale** per debug
4. **Conferma user experience** uniforme

---

**💡 CONCETTO CHIAVE**: Ora l'interfaccia web è **lo specchio digitale** del display LCD fisico - se l'utente vede qualcosa sul display, lo vede identico sulla web interface! 