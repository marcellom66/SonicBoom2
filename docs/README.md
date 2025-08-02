# Documentazione SonicBoom

Questa directory contiene tutta la documentazione del progetto SonicBoom, un sistema di carica per supercondensatori basato su ESP32-C6.

## Struttura della Documentazione

La documentazione è organizzata nelle seguenti directory:

- **datasheets/**: Datasheet e documentazione tecnica dei componenti hardware
  - **microcontroller/**: ESP32-C6 e relativi componenti
  - **power/**: Componenti di alimentazione
  - **sensors/**: Sensori di temperatura e altri sensori
  - **displays/**: Display OLED e componenti UI
- **diagrams/**: Diagrammi di architettura e flusso del sistema
- **protocols/**: Documentazione sui protocolli di comunicazione utilizzati
- **schematics/**: Schemi elettrici del sistema
- **images/**: Immagini utilizzate nella generazione della documentazione Doxygen
- **doxygen_output/**: Output generato da Doxygen (creato durante la generazione)

## Documentazione del Codice (Doxygen)

### Generazione della Documentazione

Per generare la documentazione completa del codice sorgente, eseguire:

```bash
cd /path/to/SonicBoom
doxygen docs/Doxyfile
```

La documentazione generata sarà disponibile in `docs/doxygen_output/html/index.html`.

### Requisiti

- Doxygen 1.9.0 o superiore
- Graphviz (per la generazione dei diagrammi)

### Installazione Requisiti

**macOS:**
```bash
brew install doxygen
brew install graphviz
```

**Ubuntu/Debian:**
```bash
sudo apt update
sudo apt install doxygen graphviz
```

**Windows:**
1. Scaricare e installare Doxygen da [http://www.doxygen.nl/download.html](http://www.doxygen.nl/download.html)
2. Scaricare e installare Graphviz da [https://graphviz.org/download/](https://graphviz.org/download/)
3. Aggiungere entrambi al PATH di sistema

## Linee Guida per la Documentazione del Codice

Per mantenere una documentazione di codice coerente, seguire queste linee guida:

1. **File Header:**
   ```cpp
   /**
    * @file nome_file.h
    * @brief Breve descrizione del file
    * @author Nome Autore
    * @date YYYY-MM-DD
    * 
    * Descrizione dettagliata del file e del suo scopo
    */
   ```

2. **Documentazione di Classi:**
   ```cpp
   /**
    * @class NomeClasse
    * @brief Breve descrizione della classe
    * 
    * Descrizione dettagliata della classe, del suo scopo e responsabilità.
    * Includere informazioni sul design, pattern utilizzati, ecc.
    */
   ```

3. **Documentazione di Funzioni/Metodi:**
   ```cpp
   /**
    * @brief Breve descrizione della funzione
    * 
    * Descrizione dettagliata della funzione
    * 
    * @param nome_parametro Descrizione del parametro
    * @return Descrizione del valore di ritorno
    * @throws Descrizione delle eccezioni se presenti
    * @note Eventuali note aggiuntive
    * @warning Eventuali avvertimenti
    */
   ```

4. **Documentazione dei Membri:**
   ```cpp
   int valore; ///< Descrizione del membro
   ```

5. **Gruppi di Funzionalità:**
   ```cpp
   /**
    * @defgroup nome_gruppo Nome del Gruppo
    * @brief Descrizione breve del gruppo
    * @{
    */
   
   // ... dichiarazioni ...
   
   /** @} */
   ```

## Diagrammi di Architettura e Flusso

I diagrammi principali sono disponibili in formato Mermaid nella directory `diagrams/`:

- [Diagramma di Architettura](diagrams/architecture.md): Mostra la struttura modulare del progetto
- [Diagramma di Flusso](diagrams/flow.md): Illustra il flusso di esecuzione e la macchina a stati

## Convenzioni di File e Cartelle

- I nomi dei file della documentazione devono essere chiari e descrittivi
- Utilizzare nomi in inglese o italiano ma mantenere la coerenza
- Per i datasheets, utilizzare il numero di parte come prefisso del nome del file
- Mantenere ogni documento nella cartella appropriata in base al tipo di contenuto 