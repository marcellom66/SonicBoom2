# CONFIGURAZIONE DISABILITAZIONE LCD E TASTI

## Panoramica

Il sistema SonicBoom supporta kit **headless** (senza display LCD e tasti) per installazioni dove l'interfaccia utente locale non è necessaria. Tutti i controlli rimangono disponibili tramite l'interfaccia web WiFi.

## Configurazione

### Disabilitazione LCD e Tasti

Modificare il file `src/core/config.h`:

```cpp
/**
 * @defgroup ui_config Configurazione interfaccia utente
 * @brief Opzioni per abilitare/disabilitare componenti dell'interfaccia utente
 * @{
 */
/** @brief Abilita display LCD e gestione tasti (impostare a false per kit senza LCD/tasti) */
#define ENABLE_LCD_AND_KEYS   false    // Disabilita LCD e tasti per kit headless
/** @} */
```

## Comportamento del Sistema

### Con `ENABLE_LCD_AND_KEYS = true` (Default)
- ✅ Display LCD inizializzato e funzionante
- ✅ Tasti KEY1 e KEY2 configurati e gestiti
- ✅ Interfaccia web completa disponibile
- ✅ Pin GPIO 5, 15, 6, 7 utilizzati per LCD/tasti

### Con `ENABLE_LCD_AND_KEYS = false` (Kit Headless)
- ❌ Display LCD NON inizializzato
- ❌ Tasti KEY1 e KEY2 NON configurati 
- ✅ Interfaccia web completa disponibile
- ✅ Pin GPIO 5, 15, 6, 7 disponibili per altri usi
- 🔋 Ridotto consumo energetico (nessun LCD attivo)
- 🚀 Avvio più veloce (meno inizializzazioni)

## Vantaggi Kit Headless

### Risparmio Energetico
- Nessun consumo del display LCD (~20-30mA)
- Nessun consumo retroilluminazione (~50-80mA)
- **Risparmio totale: ~70-110mA**

### Ridotta Complessità Hardware
- Meno componenti da collegare
- Meno punti di fallimento
- Installazione più semplice

### GPIO Disponibili
I pin normalmente utilizzati per LCD/tasti diventano disponibili:
- **GPIO 5** (PIN_KEY1)
- **GPIO 15** (PIN_KEY2)  
- **GPIO 6** (PIN_I2C_SDA)
- **GPIO 7** (PIN_I2C_SCL)

## Accesso alle Funzionalità

### Interfaccia Web (Sempre Disponibile)
Accedere tramite browser all'indirizzo:
- **Access Point**: `http://192.168.4.1`
- **WiFi Cliente**: `http://[IP_ESP32]`

### Funzionalità Web Disponibili
- 📊 **Monitoraggio**: Tensioni, correnti, temperature in tempo reale
- ⚙️ **Configurazione**: Parametri di carica, soglie, calibrazione
- 📈 **Grafici**: Storico dati e trend
- 🔧 **Diagnostica**: Debug, test, calibrazione remota
- 📱 **Responsive**: Ottimizzata per smartphone e tablet

### Comandi Seriali (Debug)
Tramite porta seriale (USB):
```
- adc                    # Letture immediate
- debug_sensors         # Informazioni sensori
- setv [tensione]       # Imposta tensione target
- calib_interactive     # Calibrazione interattiva
- system_status         # Stato sistema completo
```

## Vantaggi Specifici per Uso Nautico

### Installazioni Nascoste
- Installazione in compartimenti senza accesso display
- Controllo completo da cabina tramite WiFi
- Nessun foro aggiuntivo necessario per display

### Resistenza Ambientale
- Meno punti di ingresso umidità
- Ridotta esposizione a salsedine
- Maggiore affidabilità a lungo termine

### Controllo Remoto
- Monitoraggio da qualsiasi dispositivo connesso
- Accesso anche durante navigazione
- Integrazione in sistemi di monitoraggio esistenti

## Compilazione e Upload

### Modifica Configurazione
1. Aprire `src/core/config.h`
2. Modificare: `#define ENABLE_LCD_AND_KEYS   false`
3. Salvare il file

### Compilazione PlatformIO
```bash
# Compilazione normale
pio run

# Compilazione e upload (se collegato)
pio run --target upload
```

### Verifica Configurazione
Controllare output seriale all'avvio:
```
- Inizializzazione pin interfaccia utente
  Pin tasti e display I2C SALTATI (ENABLE_LCD_AND_KEYS = false)
Display LCD e tasti DISABILITATI (ENABLE_LCD_AND_KEYS = false)
Modalità headless attiva - funzionalità disponibili solo via WiFi
```

## Considerazioni Installazione

### Hardware Necessario
- ✅ ESP32-C6 
- ✅ Sensori ADC (tensioni, correnti)
- ✅ Sensori temperatura DS18B20
- ✅ Potenciometri digitali MCP4161
- ❌ Display LCD (non necessario)
- ❌ Tasti KEY1/KEY2 (non necessari)

### Collegamenti Elettrici
Tutti i collegamenti rimangono identici **eccetto**:
- Non collegare display LCD I2C
- Non collegare tasti KEY1 e KEY2
- Pin GPIO 5, 6, 7, 15 disponibili per espansioni future

### WiFi Access Point
Assicurarsi che il WiFi sia funzionante per l'accesso:
- **SSID**: `SonicBoom`
- **Password**: `superchargeit`

## Troubleshooting

### "Non Vedo il Display"
✅ **Normale** se `ENABLE_LCD_AND_KEYS = false`

### "I Tasti Non Funzionano"  
✅ **Normale** se `ENABLE_LCD_AND_KEYS = false`
🔧 **Soluzione**: Usare interfaccia web

### "Come Accedo alle Configurazioni?"
🌐 **Browser**: `http://192.168.4.1`
📱 **Mobile**: Connetti WiFi → apri browser

### "Voglio Riabilitare LCD/Tasti"
1. Modificare `config.h`: `#define ENABLE_LCD_AND_KEYS   true`
2. Ricompilare e caricare firmware
3. Collegare hardware LCD e tasti

## Note Tecniche

### Preprocessore C++
Il sistema usa direttive `#if ENABLE_LCD_AND_KEYS` per:
- Compilazione condizionale
- Esclusione codice non necessario
- Ottimizzazione automatica delle dimensioni

### Consumo Memoria
Kit headless risparmia circa:
- **Flash**: ~15-20KB (codice LCD rimosso)
- **RAM**: ~2-3KB (buffer display, variabili)

### Performance
- Avvio più veloce (~200-300ms risparmio)
- Loop principale più efficiente
- Meno interrupt e gestioni I2C

---

**Configurazione completata! Il sistema è ora ottimizzato per uso headless con controllo completo via WiFi.** 