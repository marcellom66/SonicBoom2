# 🔋 SonicBoom - Sistema di Ricarica Intelligente Supercondensatori

[![ESP32-C6](https://img.shields.io/badge/ESP32-C6-blue.svg)](https://www.espressif.com/en/products/socs/esp32-c6)
[![PlatformIO](https://img.shields.io/badge/PlatformIO-Compatible-orange.svg)](https://platformio.org/)
[![Doxygen](https://img.shields.io/badge/Docs-Doxygen-brightgreen.svg)](docs/html/index.html)
[![License](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

## 📋 Descrizione Progetto

**SonicBoom** è un sistema embedded avanzato per la gestione intelligente di supercondensatori ad alta capacità (3200-5000F) basato su ESP32-C6. Il sistema implementa algoritmi di ricarica ottimizzati, controllo precision hardware, e interfaccia web responsive per monitoraggio e controllo remoto.

### 🎯 **Obiettivi Principali**
- **Ricarica Intelligente**: Algoritmi adattivi per massima efficienza energetica
- **Sicurezza Multi-livello**: Protezioni hardware/software per operazioni critiche
- **Controllo Precision**: Regolazione fine tensione/corrente tramite potentiometri digitali
- **Monitoraggio Real-time**: Dashboard web con grafici storici e allarmi
- **Ambiente Marino**: Robustezza e affidabilità per applicazioni nautiche

## 🏗️ Architettura Sistema

### **Hardware Platform**
```
ESP32-C6 (RISC-V Dual-Core)
├── ADC Multi-Channel (12-bit)
│   ├── Battery Voltage (0-18V)
│   ├── Charging Current (±20A)
│   ├── Solar Panel (0-24V)  
│   ├── Supercap Voltage (0-15V)
│   └── System Enable Key
├── SPI Communication
│   ├── MCP4161 #1 (Current Control)
│   └── MCP4161 #2 (Voltage Control)
├── OneWire Bus
│   └── DS18B20 Temperature Sensors (4x)
├── I2C Interface
│   └── LCD Display (20x4 characters)
├── GPIO Control
│   ├── Power Sources (Battery/Solar/DC)
│   ├── DC-DC Converter Enable
│   ├── User Keys (2x)
│   └── Status LEDs
└── WiFi 6 + Bluetooth 5
    ├── Web Interface (HTTP/HTTPS)
    ├── Captive Portal Setup
    └── OTA Updates
```

### **Software Architecture**
```
┌─────────────────────────────────────────────────────────┐
│                    main.cpp                             │
│                (Sistema Principale)                     │
└─────────────────────┬───────────────────────────────────┘
                      │
        ┌─────────────┼─────────────┐
        │             │             │
   ┌────▼────┐   ┌────▼────┐   ┌────▼────┐
   │Hardware │   │Network  │   │Storage  │
   │Drivers  │   │Layer    │   │System   │
   └─────────┘   └─────────┘   └─────────┘
        │             │             │
   ┌────▼────┐   ┌────▼────┐   ┌────▼────┐
   │SuperCap │   │Web      │   │History  │
   │Charger  │   │Interface│   │Manager  │
   └─────────┘   └─────────┘   └─────────┘
        │             │             │
   ┌────▼────┐   ┌────▼────┐   ┌────▼────┐
   │ADC      │   │OTA      │   │Debug    │
   │Manager  │   │Manager  │   │Utils    │
   └─────────┘   └─────────┘   └─────────┘
```

## ⚡ Funzionalità Principali

### 🔋 **Sistema di Ricarica Intelligente**
- **Pre-carica Sicura**: Da 0V a 2V tramite batteria (60-90 min)
- **Ricarica Rapida**: Da 2V a 15V tramite DC-DC (1-2 ore)
- **Mantenimento**: Tensione target con efficienza massima
- **Selezione Automatica**: Priorità solare → DC-DC → batteria
- **Protezioni Multiple**: Sovracorrente, sovratensione, sovratemperatura

### 🌐 **Interfaccia Web Avanzata**  
- **Dashboard Real-time**: Monitoraggio parametri elettrici in tempo reale
- **Controllo Remoto**: Start/stop ricarica, impostazione parametri
- **Grafici Storici**: Visualizzazione dati temporali con zoom/pan
- **Responsive Design**: Compatibile mobile/tablet/desktop
- **API REST**: Endpoint JSON per integrazione programmatica

### 🛡️ **Sistema di Sicurezza**
- **Watchdog Multi-livello**: Hardware, software, applicativo
- **Protezione Sovracorrente**: <20A con disconnessione <1ms
- **Protezione Sovratensione**: <16V con limitazione hardware
- **Controllo Temperatura**: <70°C con throttling automatico
- **Recovery Automatico**: Auto-healing da condizioni di errore

### 📊 **Monitoraggio e Diagnostica**
- **5 Canali ADC**: Precisione 12-bit con calibrazione automatica
- **4 Sensori Temperatura**: DS18B20 distribuiti nel sistema  
- **Logging Storico**: Buffer circolari ottimizzati memoria
- **Debug Multilivello**: Sistema logging configurabile per categoria
- **Diagnostica Automatica**: Rilevamento tipo carico e anomalie

## 🚀 Quick Start

### **Prerequisiti**
- [PlatformIO](https://platformio.org/) installato
- ESP32-C6 development board
- Hardware supercondensatori e circuiteria di controllo

### **Installazione**
```bash
# Clone repository
git clone https://github.com/your-username/sonic-boom.git
cd sonic-boom

# Build e upload firmware
pio run --target upload

# Monitor seriale
pio device monitor
```

### **Primo Setup**
1. **Connessione WiFi**: Connettiti all'AP "SonicBoom" (password: "superchargeit")
2. **Configurazione**: Naviga su `http://192.168.4.1` per setup iniziale  
3. **Calibrazione**: Segui procedure guidate calibrazione ADC
4. **Test Sistema**: Verifica letture sensori e controlli base

## 📖 Documentazione

### **Documentazione Doxygen**
La documentazione completa è disponibile in formato HTML generato da Doxygen:

```bash
# Genera documentazione (se Doxygen installato)
doxygen docs/Doxyfile

# Apri documentazione
open docs/html/index.html
```

### **File Documentazione Principale**
- [`DOCUMENTAZIONE_DOXYGEN_SUPERCAP.md`](DOCUMENTAZIONE_DOXYGEN_SUPERCAP.md) - Panoramica completa documentazione
- [`docs/README.md`](docs/README.md) - Guida documentazione e convenzioni
- [`docs/diagrams/`](docs/diagrams/) - Diagrammi architettura e flusso

### **Moduli Principali Documentati**
- **Core System**: [`src/core/main.cpp`](src/core/main.cpp), [`src/core/config.h`](src/core/config.h)
- **Hardware Drivers**: [`src/hardware/supercap_charger.h`](src/hardware/supercap_charger.h), [`src/hardware/adc_manager.h`](src/hardware/adc_manager.h)
- **Network Layer**: [`src/network/web_interface.h`](src/network/web_interface.h), [`src/network/wifi_manager.h`](src/network/wifi_manager.h)
- **Storage System**: [`src/storage/history_manager.h`](src/storage/history_manager.h)

## 🔧 Configurazione

### **Parametri Hardware** (config.h)
```cpp
// Limiti sicurezza sistema
#define CHARGE_VOLTAGE_MAX    15.0f   // Tensione massima supercap (V)
#define CHARGE_CURRENT_MAX    20.0f   // Corrente massima (A)  
#define TEMP_MAX              60.0f   // Temperatura massima (°C)

// Calibrazione ADC
#define ADC_VSUPERCAP_FACTOR  6.7560f // Fattore conversione supercap
#define ADC_VBATT_FACTOR      6.745f  // Fattore conversione batteria

// Network 
#define WIFI_AP_SSID "SonicBoom"
#define WIFI_AP_PASS "superchargeit"
```

### **Configurazione Avanzata**
- **Debug System**: Configurazione livelli debug per categoria in [`src/utils/debug_utils.h`](src/utils/debug_utils.h)
- **Sistema Ricarica**: Parametri algoritmi in [`src/hardware/supercap_charger.h`](src/hardware/supercap_charger.h)
- **Interfaccia Web**: Template e API in [`src/network/web_interface.h`](src/network/web_interface.h)

## 🛠️ Sviluppo

### **Struttura Progetto**
```
sonic-boom/
├── src/                          # Codice sorgente principale
│   ├── core/                     # Sistema core e configurazione
│   ├── hardware/                 # Driver hardware e controllo
│   ├── network/                  # WiFi, web interface, OTA
│   ├── storage/                  # Gestione dati persistenti
│   ├── utils/                    # Utilities e debug system
│   └── modes/                    # Modi operativi speciali
├── docs/                         # Documentazione Doxygen
│   ├── html/                     # Output HTML generato
│   ├── diagrams/                 # Diagrammi architettura
│   └── datasheets/               # Datasheet componenti
├── data/                         # File web interface (HTML/CSS/JS)
├── backup/                       # Backup automatici sviluppo
└── auto_charger/                 # Moduli sistema ricarica avanzato
```

### **Convenzioni Codice**
- **Documentazione**: Standard Doxygen con commenti italiani
- **Naming**: camelCase variabili, PascalCase classi, UPPER_CASE costanti
- **Modularità**: Un modulo = una responsabilità specifica
- **Error Handling**: Gestione robusta errori con recovery automatico
- **Testing**: Test hardware su ogni iterazione significativa

### **Debug e Testing**
```cpp
// Abilitazione debug specifico
#include "utils/debug_utils.h"
debugSetCategoryLevel(CAT_CHARGER, DEBUG_VERBOSE);

// Test moduli specifici  
ADCManager::debugCurrentSensor(5);
mcp4161.calibrateOutputVoltage(12.0f, adc_reading);
supercap_charger->startCharging();
```

## 🚦 Stati Sistema

### **Stati di Ricarica**
- `CHARGER_STANDBY`: Sistema in attesa, monitoraggio passivo
- `CHARGER_PRE_CHARGING_MIN`: Pre-carica batteria 0-2V (sicurezza)
- `CHARGER_CHARGING_DC_PROGRESSIVE`: Ricarica DC-DC 2-15V (velocità)
- `CHARGER_CHARGING_SOLAR`: Carica/mantenimento solare (eco-friendly)
- `CHARGER_MAINTAINING`: Mantenimento tensione target (efficienza)
- `CHARGER_ERROR`: Errore con protezioni attive (sicurezza)

### **Fonti di Alimentazione**
- `SOURCE_SOLAR`: **Priorità 1** - Eco-friendly, mantenimento a lungo termine
- `SOURCE_DC_CONV`: **Priorità 2** - Ricarica rapida controllata  
- `SOURCE_BATTERY`: **Priorità 3** - Pre-carica sicura bassa tensione
- `SOURCE_NONE`: Monitoraggio senza carica attiva

## 📈 Performance

### **Specifiche Tecniche**
- **Risoluzione Controllo**: 8-bit (256 step) potentiometri digitali
- **Precisione ADC**: 12-bit (4096 livelli) con calibrazione
- **Velocità Risposta**: <1ms protezioni criticas, <100ms controllo normale
- **Efficienza Energetica**: >95% durante mantenimento, >90% ricarica rapida
- **Memoria Utilizzo**: <70% RAM, <80% Flash per espansioni future

### **Ambiente Operativo**
- **Temperatura**: -10°C to +70°C (con throttling automatico)
- **Umidità**: 10-90% RH (protezione marine-grade)  
- **Tensione Alimentazione**: 10-30V DC (wide input range)
- **Corrente Standby**: <50mA (power management avanzato)

## 🤝 Contribuzioni

Contribuzioni benvenute! Per favore:
1. Fork il repository
2. Crea feature branch (`git checkout -b feature/AmazingFeature`)
3. Commit modifiche (`git commit -m 'Add AmazingFeature'`)
4. Push al branch (`git push origin feature/AmazingFeature`)  
5. Apri Pull Request

### **Guidelines Contribuzioni**
- Seguire convenzioni documentazione Doxygen esistenti
- Aggiungere test per nuove funzionalità
- Aggiornare documentazione per modifiche API
- Verificare build e test su hardware reale quando possibile

## 📜 Licenza

Questo progetto è distribuito sotto licenza MIT. Vedi [`LICENSE`](LICENSE) per dettagli.

## 🙏 Acknowledgments

- **Espressif Systems** per la piattaforma ESP32-C6 
- **Microchip** per i potentiometri digitali MCP4161
- **Maxim Integrated** per i sensori temperatura DS18B20
- **Community PlatformIO** per toolchain eccellente
- **Community Open Source** per librerie e ispirazione

---

<div align="center">

**Sviluppato con ❤️ per applicazioni marine e sistemi energetici sostenibili**

[📖 Documentazione](docs/html/index.html) • [🐛 Issues](https://github.com/your-username/sonic-boom/issues) • [💬 Discussions](https://github.com/your-username/sonic-boom/discussions)

</div> 