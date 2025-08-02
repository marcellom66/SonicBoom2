# Sistema di Debug Centralizzato per Sonic Boom

## Panoramica

Il sistema di debug centralizzato permette di controllare i messaggi di debug per categoria e livello, rendendo il terminale pulito e mostrando solo i messaggi di interesse. Il sistema sostituisce tutti i `Serial.print()` sparsi nel codice con macro organizzate e configurabili.

## Struttura del Sistema

### File Principali
- `src/utils/debug_utils.h` - Definizioni, macro e prototipi
- `src/utils/debug_utils.cpp` - Implementazione delle funzioni
- `src/utils/debug_presets.h` - Configurazioni predefinite

### Livelli di Debug
```cpp
enum DebugLevel {
    DEBUG_NONE = 0,     // Nessun messaggio
    DEBUG_ERROR = 1,    // Solo errori critici  
    DEBUG_WARNING = 2,  // Errori e avvertimenti
    DEBUG_INFO = 3,     // Informazioni generali
    DEBUG_VERBOSE = 4   // Tutti i dettagli
};
```

### Categorie Disponibili
```cpp
enum DebugCategory {
    CAT_SYSTEM = 0,         // Sistema generale e setup
    CAT_WIFI = 1,           // Gestione WiFi e connessioni
    CAT_MQTT = 2,           // Comunicazione MQTT
    CAT_ADC = 3,            // Letture ADC e sensori
    CAT_POWER = 4,          // Gestione alimentazione
    CAT_CHARGER = 5,        // Sistema di ricarica supercap
    CAT_OTA = 6,            // Aggiornamenti OTA
    CAT_WEB = 7,            // Interfaccia web
    CAT_STORAGE = 8,        // Gestione dati storici
    CAT_CALIBRATION = 9     // Procedure di calibrazione
};
```

## Come Usare il Sistema

### 1. Includere gli Header
```cpp
#include "../utils/debug_utils.h"
#include "../utils/debug_presets.h"  // Solo se usi configurazioni predefinite
```

### 2. Inizializzazione nel setup()
```cpp
void setup() {
    Serial.begin(115200);
    
    // Inizializza il sistema di debug
    debugInit();
    
    // Applica una configurazione predefinita
    debugConfigClean(); // Modalità pulita di default
    
    // Resto del setup...
}
```

### 3. Sostituire i Serial.print()

#### Prima (vecchio sistema):
```cpp
Serial.println("WiFi connesso!");
Serial.print("IP assegnato: ");
Serial.println(WiFi.localIP());
```

#### Dopo (nuovo sistema):
```cpp
WIFI_DEBUG_INFO("WiFi connesso!");
DEBUG_INFO_PRINTF(CAT_WIFI, "IP assegnato: %s\n", WiFi.localIP().toString().c_str());
```

### 4. Macro Principali Disponibili

#### Macro Generali
```cpp
DEBUG_PRINT(categoria, livello, messaggio)     // Stampa senza newline
DEBUG_PRINTLN(categoria, livello, messaggio)   // Stampa con newline
DEBUG_PRINTF(categoria, livello, formato, ...) // Stampa formattata
```

#### Macro per Livello
```cpp
DEBUG_ERROR_PRINTLN(categoria, messaggio)
DEBUG_WARNING_PRINTLN(categoria, messaggio)
DEBUG_INFO_PRINTLN(categoria, messaggio)
DEBUG_VERBOSE_PRINTLN(categoria, messaggio)
```

#### Macro Specializzate per Categoria
```cpp
// Sistema
SYS_DEBUG_ERROR(messaggio)
SYS_DEBUG_WARNING(messaggio)
SYS_DEBUG_INFO(messaggio)
SYS_DEBUG_VERBOSE(messaggio)

// WiFi
WIFI_DEBUG_ERROR(messaggio)
WIFI_DEBUG_WARNING(messaggio)
WIFI_DEBUG_INFO(messaggio)
WIFI_DEBUG_VERBOSE(messaggio)

// ADC
ADC_DEBUG_ERROR(messaggio)
ADC_DEBUG_WARNING(messaggio)
ADC_DEBUG_INFO(messaggio)
ADC_DEBUG_VERBOSE(messaggio)

// E così via per tutte le categorie...
```

## Configurazioni Predefinite

### Modalità Disponibili
```cpp
debugConfigDevelopment();  // Debug completo (tutto verboso)
debugConfigProduction();   // Solo errori critici
debugConfigTesting();      // Focus su hardware e sensori
debugConfigNetwork();      // Focus su WiFi e MQTT
debugConfigPower();        // Focus su alimentazione
debugConfigWeb();          // Focus su interfaccia web
debugConfigClean();        // Solo messaggi essenziali
debugErrorsOnly();         // Solo errori
debugDisableAll();         // Disabilita tutto
```

### Menu Interattivo
```cpp
// Mostra il menu delle configurazioni
debugShowMenu();

// Applica una configurazione (1-9)
debugApplyConfig(1); // Development mode
debugApplyConfig(7); // Clean mode
```

### Configurazione Manuale
```cpp
// Imposta livello globale
debugSetGlobalLevel(DEBUG_INFO);

// Imposta livello per categoria specifica
debugSetCategoryLevel(CAT_WIFI, DEBUG_VERBOSE);
debugSetCategoryLevel(CAT_ADC, DEBUG_NONE);

// Abilita solo una categoria
debugEnableOnlyCategory(CAT_CHARGER, DEBUG_VERBOSE);

// Mostra configurazione corrente
debugShowConfig();
```

## Esempi Pratici

### Esempio 1: Debug Alimentazione
```cpp
// Configurazione per debug del sistema di alimentazione
debugConfigPower();

// Messaggi nel codice
POWER_DEBUG_INFO("Inizializzazione sistema alimentazione");
DEBUG_VERBOSE_PRINTF(CAT_POWER, "Tensione batteria: %.2f V\n", voltage);
CHARGER_DEBUG_WARNING("Temperatura supercap elevata");
```

### Esempio 2: Debug di Rete
```cpp
// Configurazione per debug rete
debugConfigNetwork();

// Messaggi nel codice  
WIFI_DEBUG_INFO("Tentativo connessione WiFi");
MQTT_DEBUG_VERBOSE("Messaggio MQTT ricevuto");
WEB_DEBUG_ERROR("Errore nella gestione richiesta HTTP");
```

### Esempio 3: Sviluppo
```cpp
// Durante lo sviluppo, tutto verboso
debugConfigDevelopment();

// In produzione, solo errori
debugConfigProduction();
```

## Output del Sistema

I messaggi vengono formattati con:
```
[CATEGORIA][LIVELLO] messaggio
```

Esempi:
```
[SYS][INF] Sistema inizializzato
[WIFI][ERR] Connessione fallita
[CHG][VER] Tensione supercap: 12.34 V
[CAL][WAR] Calibrazione non necessaria
```

## Configurazione Runtime via Seriale

Durante l'esecuzione, puoi cambiare la configurazione digitando nel monitor seriale:
- `1` = Development mode
- `2` = Production mode  
- `3` = Testing mode
- `4` = Network mode
- `5` = Power mode
- `6` = Web mode
- `7` = Clean mode
- `8` = Errors only
- `9` = Disable all
- `0` = Show current config

## Migrazione del Codice Esistente

### Passaggi per convertire un file:

1. **Aggiungere l'include**:
```cpp
#include "../utils/debug_utils.h"
```

2. **Identificare la categoria appropriata** per ogni Serial.print()

3. **Sostituire in base al tipo di messaggio**:
   - Errori → `*_DEBUG_ERROR()` o `DEBUG_ERROR_PRINTLN()`
   - Warning → `*_DEBUG_WARNING()` o `DEBUG_WARNING_PRINTLN()`
   - Info → `*_DEBUG_INFO()` o `DEBUG_INFO_PRINTLN()`
   - Debug dettagliato → `*_DEBUG_VERBOSE()` o `DEBUG_VERBOSE_PRINTLN()`

4. **Per messaggi formattati**:
```cpp
// Prima
Serial.print("Tensione: ");
Serial.print(voltage, 2);
Serial.println(" V");

// Dopo  
DEBUG_INFO_PRINTF(CAT_POWER, "Tensione: %.2f V\n", voltage);
```

## Vantaggi del Sistema

1. **Controllo Granulare**: Puoi abilitare/disabilitare categorie specifiche
2. **Terminale Pulito**: Mostra solo i messaggi che ti interessano
3. **Configurazioni Rapide**: Preset per diversi scenari
4. **Etichette Chiare**: Ogni messaggio è etichettato con categoria e livello
5. **Performance**: I messaggi disabilitati non consumano risorse
6. **Manutenibilità**: Codice più organizzato e facile da debuggare

## Note Importanti

- Il sistema è configurato per essere retrocompatibile
- I messaggi disabilitati non vengono processati, migliorando le performance
- Le configurazioni possono essere cambiate in runtime
- Il sistema è thread-safe per uso con FreeRTOS
- La documentazione Doxygen è integrata nel codice 