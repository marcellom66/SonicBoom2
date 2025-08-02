#!/usr/bin/env python3

import os
import sys
import shutil
import datetime
import argparse
from pathlib import Path
from colorama import init, Fore, Style

# Inizializza colorama per il supporto del colore su tutti i terminali
init()

def print_colored(message, color=Fore.WHITE):
    """Stampa un messaggio colorato"""
    print(f"{color}{message}{Style.RESET_ALL}")

def create_backup(file_path, backup_dir="backup", keep_original=True):
    """
    Crea una copia di backup di un file.
    
    Args:
        file_path: Percorso del file da backuppare
        backup_dir: Directory dove salvare il backup
        keep_original: Se True, mantiene anche una copia .original accanto all'originale
    
    Returns:
        tuple: (backup_path, original_backup_path)
    """
    # Verifica che il file esista
    file_path = Path(file_path)
    if not file_path.is_file():
        print_colored(f"Errore: Il file '{file_path}' non esiste.", Fore.RED)
        return None, None
    
    # Crea directory di backup se non esiste
    backup_dir = Path(backup_dir)
    backup_dir.mkdir(exist_ok=True)
    
    # Estrai nome file e crea nome file di backup con timestamp
    timestamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    backup_filename = f"{file_path.stem}_{timestamp}{file_path.suffix}"
    backup_path = backup_dir / backup_filename
    
    # Crea la copia
    try:
        shutil.copy2(file_path, backup_path)
        print_colored(f"Backup creato con successo: {backup_path}", Fore.GREEN)
    except Exception as e:
        print_colored(f"Errore durante la creazione del backup: {e}", Fore.RED)
        return None, None
    
    # Crea anche una copia originale se richiesto
    original_backup_path = None
    if keep_original:
        original_backup_path = Path(f"{file_path}.original")
        if not original_backup_path.exists():
            try:
                shutil.copy2(file_path, original_backup_path)
                print_colored(f"Copia originale salvata: {original_backup_path}", Fore.GREEN)
            except Exception as e:
                print_colored(f"Errore durante la creazione della copia originale: {e}", Fore.RED)
                original_backup_path = None
    
    return backup_path, original_backup_path

def main():
    """Funzione principale"""
    parser = argparse.ArgumentParser(description="Crea una copia di backup di un file")
    parser.add_argument("file_path", help="Percorso del file da backuppare")
    parser.add_argument("-d", "--dir", default="backup", help="Directory di backup (default: 'backup')")
    parser.add_argument("--no-original", action="store_true", help="Non salvare la copia .original")
    
    args = parser.parse_args()
    
    create_backup(args.file_path, args.dir, not args.no_original)

if __name__ == "__main__":
    main() 