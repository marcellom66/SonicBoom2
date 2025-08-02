#!/bin/bash

# Script per caricare il firmware e avviare automaticamente il monitor seriale

# Colori per i messaggi
GREEN='\033[0;32m'
BLUE='\033[0;34m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m' # No Color

echo -e "${BLUE}===========================================================${NC}"
echo -e "${BLUE}    Upload Firmware e Avvio Monitor Seriale Automatico     ${NC}"
echo -e "${BLUE}===========================================================${NC}"

# Esegui il comando di upload
echo -e "${YELLOW}Caricamento firmware in corso...${NC}"
platformio run --target upload

# Controlla se l'upload è avvenuto con successo
if [ $? -eq 0 ]; then
    echo -e "${GREEN}Upload completato con successo!${NC}"
    
    # Attendi un breve momento per permettere al dispositivo di riavviarsi
    echo -e "${YELLOW}Attesa riavvio dispositivo...${NC}"
    sleep 1
    
    # Avvia il monitor seriale
    echo -e "${YELLOW}Avvio monitor seriale...${NC}"
    platformio device monitor
else
    echo -e "${RED}Errore durante il caricamento del firmware${NC}"
    exit 1
fi
