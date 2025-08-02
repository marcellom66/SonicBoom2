#!/bin/bash

# Script per creare una copia di backup di un file nel progetto PlatformIO
# Uso: ./backup_file.sh <percorso_file>
# Esempio: ./backup_file.sh src/main.cpp

# Colori per output
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m' # No Color

# Funzione per stampare messaggi
print_message() {
    echo -e "${2}${1}${NC}"
}

# Verifica argomenti
if [ $# -lt 1 ]; then
    print_message "Errore: Nessun file specificato." "$RED"
    print_message "Uso: $0 <percorso_file>" "$YELLOW"
    print_message "Esempio: $0 src/main.cpp" "$YELLOW"
    exit 1
fi

# Percorso file da backuppare
FILE_PATH=$1

# Verifica che il file esista
if [ ! -f "$FILE_PATH" ]; then
    print_message "Errore: Il file '$FILE_PATH' non esiste." "$RED"
    exit 1
fi

# Crea directory di backup se non esiste
BACKUP_DIR="backup"
if [ ! -d "$BACKUP_DIR" ]; then
    mkdir -p "$BACKUP_DIR"
    print_message "Directory di backup '$BACKUP_DIR' creata." "$GREEN"
fi

# Estrai nome file e estensione
FILENAME=$(basename -- "$FILE_PATH")
EXT="${FILENAME##*.}"
NAME="${FILENAME%.*}"

# Crea nome file di backup con timestamp
TIMESTAMP=$(date +"%Y%m%d_%H%M%S")
BACKUP_FILENAME="${NAME}_${TIMESTAMP}.${EXT}"
BACKUP_PATH="${BACKUP_DIR}/${BACKUP_FILENAME}"

# Crea la copia
cp "$FILE_PATH" "$BACKUP_PATH"

# Verifica il risultato
if [ $? -eq 0 ]; then
    print_message "Backup creato con successo: $BACKUP_PATH" "$GREEN"
else
    print_message "Errore durante la creazione del backup." "$RED"
    exit 1
fi

# Crea anche una copia con suffisso .original (se non esiste già)
ORIGINAL_BACKUP="${FILE_PATH}.original"
if [ ! -f "$ORIGINAL_BACKUP" ]; then
    cp "$FILE_PATH" "$ORIGINAL_BACKUP"
    print_message "Copia originale salvata: $ORIGINAL_BACKUP" "$GREEN"
fi

exit 0 