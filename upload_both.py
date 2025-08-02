#!/usr/bin/env python
# -*- coding: utf-8 -*-

import subprocess
import threading
import sys
import time

def run_upload(env_name):
    """Esegue il comando di upload per l'ambiente specificato"""
    print("[INFO] Avvio upload per {}...".format(env_name))
    
    # Prepara il comando
    cmd = ["pio", "run", "-e", env_name, "-t", "upload"]
    
    # Esegui il processo
    process = subprocess.Popen(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        universal_newlines=True
    )
    
    # Leggi l'output in tempo reale
    success = True
    for line in process.stdout:
        sys.stdout.write("[{}] {}".format(env_name, line))
        if "Error" in line or "error" in line or "failed" in line or "FAILED" in line:
            success = False
    
    # Attendi il completamento
    process.wait()
    
    # Verifica lo stato di uscita
    if process.returncode != 0:
        success = False
    
    return success

def main():
    print("=== UPLOAD PARALLELO ESP32-C6 ===")
    
    # Lista degli ambienti da caricare
    envs = ["esp32-c6-1", "esp32-c6-2"]
    
    # Crea i thread
    threads = []
    results = {}
    
    for env in envs:
        thread = threading.Thread(target=lambda e=env: results.update({e: run_upload(e)}))
        threads.append(thread)
        thread.start()
    
    # Attendi il completamento di tutti i thread
    for thread in threads:
        thread.join()
    
    # Mostra i risultati
    print("\n=== RISULTATI UPLOAD ===")
    all_success = True
    
    for env, success in results.items():
        if success:
            print("[OK] {}: Upload completato con successo".format(env))
        else:
            print("[ERRORE] {}: Upload fallito".format(env))
            all_success = False
    
    if all_success:
        print("[SUCCESSO] Upload completato su tutte le schede!")
        sys.exit(0)
    else:
        print("[ATTENZIONE] Errore durante l'upload di almeno una scheda")
        sys.exit(1)

if __name__ == "__main__":
    main() 