# Diagramma di Architettura del Progetto SonicBoom

Questo diagramma mostra la struttura modulare del progetto SonicBoom, illustrando i componenti principali e le loro relazioni.

```mermaid
%%{init: { 
  'theme': 'base', 
  'themeVariables': { 
    'primaryColor': '#ffffff', 
    'primaryTextColor': '#000000',
    'primaryBorderColor': '#4040ff',
    'lineColor': '#4040ff',
    'edgeLabelBackground': '#ffffff',
    'fontSize': '16px'
  } 
}}%%
graph TD
    %% Modulo principale
    Main[main.cpp] --> Hardware
    Main --> System
    Main --> UI
    Main --> Network
    
    %% Modulo Hardware
    subgraph Hardware[Moduli Hardware]
        ADC[ADC\nsensors.h/cpp] --- DigPot[Digital Potentiometer\ndigital_potentiometer.h/cpp]
        TempSensors[Temperature\ntemperature.h/cpp] --- PowerControl[Power Control\npower_control.h/cpp]
    end
    
    %% Modulo Sistema
    subgraph System[Moduli Sistema]
        ChargingSystem[Charging System\ncharging_system.h/cpp] --- ChargeCurves[Charge Curves\ncharge_curves.h/cpp]
        ChargingSystem --- OtaManager[OTA Manager\nota_manager.h/cpp]
    end
    
    %% Modulo UI
    subgraph UI[Moduli UI]
        Display[Display\ndisplay.h/cpp]
    end
    
    %% Modulo Network
    subgraph Network[Moduli Network]
        WebServer[Web Server\nweb_server.h/cpp]
        NetworkTypes[Network Types\nNetworkTypes.h]
        NetworkDisabled[Network Disabled\nNetworkDisabled.h]
        
        NetworkTypes --> NetworkDisabled
        NetworkTypes --> WebServer
    end
    
    %% Interazioni principali
    Hardware --> System
    System --> Hardware
    System --> UI
    UI --> Hardware
    Network --> System
    
    %% Include principale
    SonicBoom[SonicBoom.h] --> Main
    
    %% Configurazione
    Config[config.h] --> Main
    Config --> Hardware
    Config --> System
    Config --> UI
    Config --> Network
    
    %% Compatibilità Hardware
    Hardware_Compat[Hardware Compatibility\nhal_compat.h\nesp32c6_serial_compat.h] --> SonicBoom
    
    %% Stili per nodi e gruppi
    classDef configNode fill:#b3ffb3,stroke:#00aa00,stroke-width:2px,color:#006600
    classDef compatNode fill:#ffb3b3,stroke:#aa0000,stroke-width:2px,color:#880000
    classDef hardwareModule fill:#b3d9ff,stroke:#0000aa,stroke-width:2px,color:#000088
    classDef systemModule fill:#ffffb3,stroke:#aaaa00,stroke-width:2px,color:#888800
    classDef uiModule fill:#ffcc99,stroke:#aa6600,stroke-width:2px,color:#884400
    classDef networkModule fill:#d9b3ff,stroke:#6600aa,stroke-width:2px,color:#440077
    classDef mainHeader fill:#d194ff,stroke:#aa00aa,stroke-width:3px,color:#770077
    
    %% Applicazione stili
    class SonicBoom mainHeader
    class Config configNode
    class Hardware_Compat compatNode
    class Hardware hardwareModule
    class System systemModule
    class UI uiModule
    class Network networkModule
    class ADC,DigPot,TempSensors,PowerControl hardwareModule
    class ChargingSystem,ChargeCurves,OtaManager systemModule
    class Display uiModule
    class WebServer,NetworkTypes,NetworkDisabled networkModule
```

## Descrizione dei Moduli

### Moduli Hardware
- **ADC**: Gestione dei convertitori analogico-digitali per lettura tensioni e correnti
- **Digital Potentiometer**: Controllo dei potenziometri digitali per regolazione tensione/corrente
- **Temperature**: Gestione dei sensori di temperatura DS18B20
- **Power Control**: Controllo degli switch di potenza per fonti di alimentazione

### Moduli Sistema
- **Charging System**: Sistema principale di gestione della carica
- **Charge Curves**: Algoritmi e curve di carica per supercondensatori
- **OTA Manager**: Gestione aggiornamenti Over-The-Air

### Modulo UI
- **Display**: Gestione del display OLED e interfaccia utente

### Moduli Network
- **Web Server**: Server web per interfaccia remota
- **Network Types**: Definizioni comuni per la rete
- **Network Disabled**: Implementazioni stub quando la rete è disabilitata

### File Principali
- **SonicBoom.h**: Header principale del progetto
- **config.h**: Configurazione globale del sistema
- **Hardware Compatibility**: File di compatibilità per ESP32-C6 