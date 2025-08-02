#!/usr/bin/env python
# -*- coding: utf-8 -*-

"""
Questo script sostituisce direttamente il comando di upload di PlatformIO
con il nostro selettore di schede personalizzato.
"""

Import("env")
import os
import sys
import subprocess

# Salva il comando di upload originale
original_upload_command = env.get("UPLOADCMD", None)

# Definisci la nuova funzione di upload
def custom_upload_command(source, target, env):
    print("\n=======================================")
    print("AVVIO SELETTORE SCHEDE ESP INTERATTIVO")
    print("=======================================\n")
    
    # Esegui lo script upload_chooser.py
    result = subprocess.call(["python", "upload_chooser.py"])
    
    # Se l'upload_chooser ha fallito e abbiamo il comando originale, prova con quello
    if result != 0 and original_upload_command:
        print("\nSelettore interattivo fallito, utilizzo metodo standard...")
        return original_upload_command(source, target, env)
    
    return result

# Sostituisci il comando di upload
env.Replace(UPLOADCMD=custom_upload_command)

print("\n==> ESP Uploader: Selettore interattivo attivato per il comando 'upload'")
print("==> Esegui 'pio run -t upload' per utilizzare il selettore interattivo\n") 