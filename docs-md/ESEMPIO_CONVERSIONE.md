# Esempio di Conversione al Sistema Debug Centralizzato

## File di Esempio: Prima della Conversione

```cpp
// src/network/wifi_manager.cpp (PRIMA)
#include "wifi_manager.h"
#include "storage_manager.h"
#include <WiFi.h>

void setupWiFi() {
    String chipId = String((uint32_t)ESP.getEfuseMac(), HEX);
    AP_SSID = String(AP_SSID_PREFIX) + "_" + chipId;
    
    Serial.print("WiFi: SSID AP generato: ");
    Serial.println(AP_SSID);
    
    apOnlyModeActive = false;
}

bool connectToWiFi() {
    if (apOnlyModeActive) {
        Serial.println("WiFi: Modalità solo Access Point attiva, skip connessione client");
        return false;
    }
    
    String ssid, password;
    if (!getWiFiCredentials(ssid, password)) {
        Serial.println("WiFi: Nessuna credenziale salvata");
        return false;
    }
    
    Serial.print("WiFi: Tentativo connessione a ");
    Serial.println(ssid);
    
    WiFi.begin(ssid.c_str(), password.c_str());
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.print("WiFi: Connesso! IP: ");
        Serial.println(WiFi.localIP());
        return true;
    } else {
        Serial.println("WiFi: Connessione fallita");
        return false;
    }
}
```

## File di Esempio: Dopo la Conversione

```cpp
// src/network/wifi_manager.cpp (DOPO)
#include "wifi_manager.h"
#include "storage_manager.h"
#include "../utils/debug_utils.h"  // ← AGGIUNTO
#include <WiFi.h>

void setupWiFi() {
    String chipId = String((uint32_t)ESP.getEfuseMac(), HEX);
    AP_SSID = String(AP_SSID_PREFIX) + "_" + chipId;
    
    // Prima: Serial.print("WiFi: SSID AP generato: "); Serial.println(AP_SSID);
    DEBUG_INFO_PRINTF(CAT_WIFI, "WiFi: SSID AP generato: %s\n", AP_SSID.c_str());
    
    apOnlyModeActive = false;
}

bool connectToWiFi() {
    if (apOnlyModeActive) {
        // Prima: Serial.println("WiFi: Modalità solo Access Point attiva, skip connessione client");
        WIFI_DEBUG_INFO("WiFi: Modalità solo Access Point attiva, skip connessione client");
        return false;
    }
    
    String ssid, password;
    if (!getWiFiCredentials(ssid, password)) {
        // Prima: Serial.println("WiFi: Nessuna credenziale salvata");
        WIFI_DEBUG_WARNING("WiFi: Nessuna credenziale salvata");
        return false;
    }
    
    // Prima: Serial.print("WiFi: Tentativo connessione a "); Serial.println(ssid);
    DEBUG_INFO_PRINTF(CAT_WIFI, "WiFi: Tentativo connessione a %s\n", ssid.c_str());
    
    WiFi.begin(ssid.c_str(), password.c_str());
    
    if (WiFi.status() == WL_CONNECTED) {
        // Prima: Serial.print("WiFi: Connesso! IP: "); Serial.println(WiFi.localIP());
        DEBUG_INFO_PRINTF(CAT_WIFI, "WiFi: Connesso! IP: %s\n", WiFi.localIP().toString().c_str());
        return true;
    } else {
        // Prima: Serial.println("WiFi: Connessione fallita");
        WIFI_DEBUG_ERROR("WiFi: Connessione fallita");
        return false;
    }
}
```

## Passaggi della Conversione

### 1. Aggiungere l'Include
```cpp
#include "../utils/debug_utils.h"
```

### 2. Identificare la Categoria
Per il WiFi manager, la categoria appropriata è `CAT_WIFI`.

### 3. Convertire i Messaggi per Tipo

#### Messaggi Informativi
```cpp
// Prima
Serial.println("WiFi connesso");

// Dopo
WIFI_DEBUG_INFO("WiFi connesso");
// oppure
DEBUG_INFO_PRINTLN(CAT_WIFI, "WiFi connesso");
```

#### Messaggi di Errore
```cpp
// Prima
Serial.println("Errore connessione WiFi");

// Dopo
WIFI_DEBUG_ERROR("Errore connessione WiFi");
// oppure
DEBUG_ERROR_PRINTLN(CAT_WIFI, "Errore connessione WiFi");
```

#### Messaggi con Variabili
```cpp
// Prima
Serial.print("IP assegnato: ");
Serial.println(WiFi.localIP());

// Dopo
DEBUG_INFO_PRINTF(CAT_WIFI, "IP assegnato: %s\n", WiFi.localIP().toString().c_str());
```

#### Messaggi con Numeri
```cpp
// Prima
Serial.print("Tentativo #");
Serial.print(attempt);
Serial.println(" fallito");

// Dopo
DEBUG_WARNING_PRINTF(CAT_WIFI, "Tentativo #%d fallito\n", attempt);
```

## Configurazioni di Debug per WiFi

### Durante lo Sviluppo
```cpp
void setup() {
    debugInit();
    debugConfigNetwork(); // Abilita debug verboso per WiFi e MQTT
    // resto del setup...
}
```

### In Produzione
```cpp
void setup() {
    debugInit();
    debugConfigProduction(); // Solo errori critici
    // resto del setup...
}
```

### Solo Debug WiFi
```cpp
void setup() {
    debugInit();
    debugEnableOnlyCategory(CAT_WIFI, DEBUG_VERBOSE);
    // resto del setup...
}
```

## Output Risultante

### Con Debug Abilitato
```
[WIFI][INF] WiFi: SSID AP generato: SonicBoom_ABC123
[WIFI][INF] WiFi: Tentativo connessione a MyNetwork
[WIFI][INF] WiFi: Connesso! IP: 192.168.1.100
```

### Con Debug Disabilitato
```
(nessun output)
```

### Solo Errori
```
[WIFI][ERR] WiFi: Connessione fallita
```

## Vantaggi della Conversione

1. **Controllo Granulare**: Puoi abilitare/disabilitare solo i messaggi WiFi
2. **Etichette Chiare**: Ogni messaggio è etichettato con categoria e livello
3. **Performance**: I messaggi disabilitati non consumano risorse
4. **Configurazioni Rapide**: Preset per diversi scenari di debug
5. **Terminale Pulito**: Mostra solo quello che ti interessa

## Comandi Runtime

Durante l'esecuzione, puoi cambiare la configurazione:
- Digita `4` nel monitor seriale per abilitare solo debug di rete
- Digita `9` per disabilitare tutto il debug
- Digita `0` per vedere la configurazione corrente 