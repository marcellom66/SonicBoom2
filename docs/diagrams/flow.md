# Diagramma di Flusso del Sistema SonicBoom

Questo diagramma mostra il flusso di esecuzione principale del sistema SonicBoom e la transizione tra i vari stati operativi.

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
stateDiagram-v2
    [*] --> Idle: Avvio
    
    state "Inizializzazione" as Init {
        [*] --> InitHW: setup()
        InitHW --> InitSystem: Inizializza Hardware
        InitSystem --> InitNetwork: Inizializza Sistema
        InitNetwork --> [*]: Inizializza Rete
    }
    
    [*] --> Idle: Inizializzazione completata
    
    Idle --> ChargingBattery: Chiave inserita
    Idle --> Error: Errore rilevato
    
    ChargingBattery --> ChargingSolar: Pannello solare disponibile
    ChargingBattery --> Idle: Chiave rimossa
    ChargingBattery --> Error: Sovratemperatura
    
    ChargingSolar --> ChargingBattery: Tensione solare insufficiente
    ChargingSolar --> Idle: Chiave rimossa
    ChargingSolar --> Error: Sovratemperatura
    
    Error --> Idle: Reset manuale / Timeout
    
    state "Loop Principale" as MainLoop {
        [*] --> UpdateSensors: loop()
        UpdateSensors --> UpdateCharging: Aggiorna letture
        UpdateCharging --> HandleButtons: Aggiorna carica
        HandleButtons --> UpdateStateLogic: Gestisci input utente
        UpdateStateLogic --> UpdateDisplay: Aggiorna stato
        UpdateDisplay --> UpdateNetwork: Aggiorna UI
        UpdateNetwork --> [*]: Aggiorna comunicazione
    }
    
    classDef idleState fill:#b3d9ff,stroke:#0000aa,stroke-width:2px,color:#000088
    classDef chargingState fill:#b3ffb3,stroke:#00aa00,stroke-width:2px,color:#006600
    classDef errorState fill:#ffb3b3,stroke:#aa0000,stroke-width:2px,color:#880000
    classDef initState fill:#ffffb3,stroke:#aaaa00,stroke-width:2px,color:#888800
    classDef loopState fill:#d9b3ff,stroke:#6600aa,stroke-width:2px,color:#440077
    
    class Idle idleState
    class ChargingBattery,ChargingSolar chargingState
    class Error errorState
    class Init initState
    class MainLoop loopState
    class InitHW,InitSystem,InitNetwork initState
    class UpdateSensors,UpdateCharging,HandleButtons,UpdateStateLogic,UpdateDisplay,UpdateNetwork loopState
```

## Descrizione degli Stati

### Stati Principali del Sistema
- **Idle**: Sistema in attesa, tutte le alimentazioni disattivate
- **ChargingBattery**: Carica da batteria 12V in corso
- **ChargingSolar**: Carica da pannello solare in corso
- **Error**: Stato di errore (sovratemperatura o altro malfunzionamento)

### Fasi di Inizializzazione
- **InitHW**: Inizializzazione delle periferiche hardware (ADC, display, ecc.)
- **InitSystem**: Inizializzazione del sistema di carica
- **InitNetwork**: Inizializzazione delle funzionalità di rete (se abilitate)

### Fasi del Loop Principale
- **UpdateSensors**: Lettura di sensori di temperatura, tensione e corrente
- **UpdateCharging**: Gestione del sistema di carica
- **HandleButtons**: Gestione dell'input utente tramite pulsanti
- **UpdateStateLogic**: Aggiornamento della macchina a stati principale
- **UpdateDisplay**: Aggiornamento dell'interfaccia utente sul display
- **UpdateNetwork**: Aggiornamento della comunicazione di rete (se abilitata)

## Transizioni di Stato

Le transizioni tra gli stati del sistema avvengono in base a:
- Interazione dell'utente (pressione pulsanti, inserimento chiave)
- Condizioni ambientali (tensione solare, temperatura)
- Errori rilevati (sovratemperatura, sovratensione)

La macchina a stati garantisce una gestione sicura e prevedibile del sistema di carica in tutte le condizioni operative. 