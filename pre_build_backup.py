#!/usr/bin/env python3
"""
Script pre-build per PlatformIO che crea automaticamente backup dei file sorgente.
Da aggiungere in platformio.ini con:
[env:your_env]
extra_scripts = pre:pre_build_backup.py
"""

import os
import sys
import shutil
import datetime
from pathlib import Path
import glob

Import("env")

# Directory di configurazione
SRC_DIR = "src"
BACKUP_DIR = "backup"
IMPORTANT_FILES = [
    "src/main.cpp",
    "src/mqtt_handler.cpp",
    "src/web_interface.cpp",
    "src/led_controller.cpp",
    "platformio.ini"
]

# Ogni quanti backup eliminare il più vecchio
CLEANUP_THRESHOLD = 10

def backup_files(files_to_backup, backup_dir):
    """
    Esegue il backup dei file specificati e gestisce la pulizia automatica
    
    Args:
        files_to_backup: Lista di file da backuppare
        backup_dir: Directory dove salvare i backup
    """
    # Crea directory di backup se non esiste
    os.makedirs(backup_dir, exist_ok=True)

    # Data e ora corrente per il backup
    timestamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    
    # Esegui il backup di ogni file
    for file_path in files_to_backup:
        if not os.path.isfile(file_path):
            continue
            
        # Crea il nome del file di backup
        base_name = os.path.basename(file_path)
        name, ext = os.path.splitext(base_name)
        backup_filename = f"{name}_{timestamp}{ext}"
        backup_path = os.path.join(backup_dir, backup_filename)
        
        # Copia il file
        try:
            shutil.copy2(file_path, backup_path)
            print(f"Backup creato: {backup_path}")
            
            # Crea anche il file .original se non esiste
            original_backup = f"{file_path}.original"
            if not os.path.exists(original_backup):
                shutil.copy2(file_path, original_backup)
                print(f"Copia originale creata: {original_backup}")
                
            # Gestione della pulizia automatica - elimina un backup ogni CLEANUP_THRESHOLD
            pattern = f"{name}_*{ext}"
            existing_backups = sorted(glob.glob(os.path.join(backup_dir, pattern)))
            if len(existing_backups) >= CLEANUP_THRESHOLD:
                # Rimuovi il backup più vecchio
                oldest_backup = existing_backups[0]
                os.remove(oldest_backup)
                print(f"Pulizia automatica: rimosso backup obsoleto {oldest_backup}")
                
        except Exception as e:
            print(f"Errore durante il backup di {file_path}: {e}")

# Funzione pre-build per PlatformIO
def pre_build_backup(source, target, env):
    """
    Funzione chiamata prima della build
    
    Args:
        source: Sorgenti di PlatformIO
        target: Target di PlatformIO
        env: Ambiente di PlatformIO
    """
    print("=== Esecuzione backup pre-build ===")
    
    # Modalità 1: backup solo dei file importanti
    backup_files(IMPORTANT_FILES, BACKUP_DIR)
    
    # Modalità 2 (alternativa): backup di tutti i file .cpp e .h in src/
    # cpp_files = glob.glob(os.path.join(SRC_DIR, "*.cpp"))
    # h_files = glob.glob(os.path.join(SRC_DIR, "*.h"))
    # all_files = cpp_files + h_files
    # backup_files(all_files, BACKUP_DIR)
    
    print("=== Backup pre-build completato ===")
    return None  # Deve restituire None per indicare successo

# Aggiungi la funzione pre_build_backup come azione precedente alla compilazione
env.AddPreAction("buildprog", pre_build_backup) 