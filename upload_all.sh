#!/bin/bash
# Script per caricare firmware su due ESP32-C6 contemporaneamente

echo "Avvio upload parallelo su entrambe le ESP32-C6..."

# Esegui il primo upload in background
pio run -e esp32-c6-1 -t upload &
PID1=$!

# Esegui il secondo upload in background
pio run -e esp32-c6-2 -t upload &
PID2=$!

# Attendi il completamento di entrambi i processi
echo "Upload in corso su entrambe le schede..."
wait $PID1
STATUS1=$?
wait $PID2
STATUS2=$?

# Mostra il risultato
echo ""
echo "=== RISULTATI UPLOAD ==="
if [ $STATUS1 -eq 0 ]; then
    echo "✅ ESP32-C6-1: Upload completato con successo"
else
    echo "❌ ESP32-C6-1: Upload fallito (errore $STATUS1)"
fi

if [ $STATUS2 -eq 0 ]; then
    echo "✅ ESP32-C6-2: Upload completato con successo"
else
    echo "❌ ESP32-C6-2: Upload fallito (errore $STATUS2)"
fi

if [ $STATUS1 -eq 0 ] && [ $STATUS2 -eq 0 ]; then
    echo "✨ Upload completo su entrambe le schede!"
    exit 0
else
    echo "⚠️ Attenzione: almeno un upload non è riuscito"
    exit 1
fi 