# Strumenti di Backup per il Progetto Lampada WiFi

Questo progetto include strumenti per la gestione automatica dei backup dei file sorgente, garantendo che tu abbia sempre accesso alle versioni originali dei file.

## Contenuti
- `backup_file.sh` - Script Bash per il backup manuale di singoli file
- `backup_file.py` - Script Python per il backup manuale di singoli file 
- `pre_build_backup.py` - Script di automazione integrato con PlatformIO

## Funzionalità

Gli strumenti di backup offrono le seguenti funzionalità:

1. **Backup durante la compilazione**: Viene eseguito automaticamente un backup dei file critici ogni volta che esegui una compilazione con PlatformIO
2. **Backup manuale on-demand**: Puoi eseguire manualmente il backup di qualsiasi file del progetto quando necessario
3. **Copia originale**: Per ogni file di cui fai il backup, viene salvata una copia ".original" che mantiene la versione originale

## Uso degli strumenti di backup

### 1. Backup Automatico Pre-Build

Il backup automatico è già configurato nel file `platformio.ini` e non richiede nessuna azione da parte tua. Ogni volta che esegui una compilazione con PlatformIO, i file critici verranno automaticamente salvati nella directory `backup/` con un timestamp nel nome.

### 2. Backup Manuale con Bash

```bash
./backup_file.sh src/main.cpp
```

Questo comando creerà:
- Un backup con timestamp nella directory `backup/` (es: `backup/main_20240322_153045.cpp`)
- Una copia `.original` accanto all'originale (es: `src/main.cpp.original`) se non esiste già

### 3. Backup Manuale con Python

```bash
./backup_file.py src/main.cpp
```

Opzioni aggiuntive:
- `-d`, `--dir`: Specifica una directory di backup diversa (default: `backup/`)
- `--no-original`: Non creare la copia `.original`

Esempio:
```bash
./backup_file.py src/main.cpp -d backups --no-original
```

## Ripristino da Backup

Per ripristinare un file dalla sua versione originale:

```bash
cp src/main.cpp.original src/main.cpp
```

Per ripristinare da un backup con timestamp:

```bash
cp backup/main_20240322_153045.cpp src/main.cpp
```

## Personalizzazione

Puoi personalizzare lo script di backup automatico modificando `pre_build_backup.py`:

1. Modifica la lista `IMPORTANT_FILES` per aggiungere o rimuovere file dal backup automatico
2. Decommenta la modalità alternativa per fare il backup di tutti i file .cpp e .h nella directory src/

## Note

- I backup vengono salvati nella directory `backup/` nella root del progetto
- Le copie originali (.original) vengono create solo la prima volta che fai il backup di un file
- Ogni backup con timestamp include la data e l'ora in cui è stato creato 