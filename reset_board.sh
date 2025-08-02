#!/bin/bash
# Script per forzare il reset della scheda ESP32-C6 dopo l'upload

PORT="/dev/cu.usbmodem112101"

echo "======================="
echo "Reset Forzato ESP32-C6"
echo "======================="
echo "Forzo il reset della scheda collegata a $PORT..."

# Metodo 1: Usando stty per manipolare le linee DTR e RTS
echo "Tentativo 1: Reset DTR/RTS..."
stty -f $PORT 115200 -hupcl
sleep 0.1
stty -f $PORT 115200 hupcl
sleep 0.5

# Metodo 2: Usando Python per un reset più affidabile
echo "Tentativo 2: Reset Python..."
python3 -c "
import time
import serial
try:
    # Apri la porta seriale
    ser = serial.Serial('$PORT', 115200)
    # Toggle DTR (equivalente al pulsante RESET)
    ser.setDTR(False)
    time.sleep(0.1)
    ser.setDTR(True)
    time.sleep(0.1)
    ser.setDTR(False)
    # Toggle RTS come backup
    ser.setRTS(False)
    time.sleep(0.1)
    ser.setRTS(True)
    time.sleep(0.1)
    ser.setRTS(False)
    # Chiudi la connessione
    ser.close()
    print('Reset della scheda completato con successo')
except Exception as e:
    print(f'Errore: {e}')
    print('ALTERNATIVA: Premi manualmente il pulsante RESET sulla scheda')
"

echo ""
echo "Reset completato. Avvio monitor seriale in 2 secondi..."
sleep 2
platformio device monitor --port $PORT 