#!/bin/bash
# Script per caricare il firmware su una scheda ESP32-C6 selezionata interattivamente

# Usa arch per assicurarsi che i comandi vengano eseguiti con l'architettura corretta
if [[ "$(uname -m)" == "arm64" ]]; then
    echo "Rilevato Mac con Apple Silicon, utilizzo architettura nativa arm64"
    export ARCHFLAGS="-arch arm64"
    # Evita di utilizzare xcrun
    export SDKROOT=$(xcrun --show-sdk-path 2>/dev/null || echo "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk")
fi

# Verifica quali versioni di Python sono disponibili
PYTHON_CMD=""

# Elenco di percorsi possibili di Python da controllare
PYTHON_PATHS=(
    "/opt/homebrew/bin/python3"  # Homebrew Python per Apple Silicon
    "/usr/bin/python3"
    "/usr/local/bin/python3"
    "/usr/bin/python"
    "python3"
    "python"
)

# Cerca il primo Python disponibile
for cmd in "${PYTHON_PATHS[@]}"; do
    if command -v "$cmd" >/dev/null 2>&1; then
        PYTHON_CMD="$cmd"
        echo "Utilizzo Python: $PYTHON_CMD"
        break
    fi
done

if [ -z "$PYTHON_CMD" ]; then
    echo "ERRORE: Impossibile trovare Python. Assicurati che sia installato."
    exit 1
fi

# Esegui lo script Python - assicurati che venga eseguito con l'architettura corretta
if [[ "$(uname -m)" == "arm64" ]]; then
    echo "Esecuzione in modalità nativa arm64"
    $PYTHON_CMD upload_chooser.py
else
    $PYTHON_CMD upload_chooser.py
fi 