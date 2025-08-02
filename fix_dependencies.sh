#!/bin/bash

echo "🧹 Pulizia cache PlatformIO..."

# Elimina la cartella build locale
echo "Eliminazione cartella .pio/build..."
rm -rf .pio/build

# Elimina la cache globale di PlatformIO
echo "Pulizia cache globale di PlatformIO..."
rm -rf ~/.platformio/.cache

# Pulizia della cache delle librerie
echo "Pulizia cache delle librerie..."
find ~/.platformio/packages -type d -name "libdeps" -exec rm -rf {} \; 2>/dev/null || true

echo "✅ Cache eliminata con successo!"
echo "Ora puoi compilare il progetto con una cache pulita."
echo "La prossima compilazione sarà più lenta ma risolverà eventuali problemi di dipendenze."

exit 0 