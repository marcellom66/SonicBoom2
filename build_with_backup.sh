#!/bin/bash

# Script che assicura l'esecuzione dei backup prima di compilare il progetto
# Uso: ./build_with_backup.sh [env_name]

# Colori per output
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Funzione per stampare messaggi
print_message() {
    echo -e "${2}${1}${NC}"
}

# Ambiente di build predefinito
ENV_NAME=${1:-esp32-c6}

print_message "=== Script di build con backup ===" "${BLUE}"
print_message "Ambiente selezionato: ${ENV_NAME}" "${YELLOW}"

# Crea directory di backup se non esiste
if [ ! -d "backup" ]; then
    mkdir -p backup
    print_message "Directory di backup 'backup' creata." "${GREEN}"
fi

# Lista dei file critici da backuppare
CRITICAL_FILES=(
    "src/main.cpp"
    "src/mqtt_handler.cpp"
    "src/web_interface.cpp"
    "src/led_controller.cpp"
    "platformio.ini"
)

print_message "Esecuzione backup manuale dei file critici..." "${YELLOW}"

# Per ogni file critico, esegui il backup manuale
for file in "${CRITICAL_FILES[@]}"; do
    if [ -f "$file" ]; then
        # Esegui backup usando lo script bash esistente
        ./backup_file.sh "$file"
    else
        print_message "File '$file' non trovato, skipping backup." "${YELLOW}"
    fi
done

print_message "Backup completato, avvio compilazione..." "${GREEN}"

# Esegui il comando di compilazione PlatformIO
print_message "Esecuzione: pio run -e ${ENV_NAME}" "${BLUE}"
pio run -e "$ENV_NAME"

BUILD_RESULT=$?
if [ $BUILD_RESULT -eq 0 ]; then
    print_message "Compilazione completata con successo!" "${GREEN}"
else
    print_message "Compilazione fallita con codice: ${BUILD_RESULT}" "${YELLOW}"
fi

exit $BUILD_RESULT 