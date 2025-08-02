#!/usr/bin/env python
# -*- coding: utf-8 -*-

import sys
import os
import subprocess
import time
from threading import Thread
from platformio.project.config import ProjectConfig

class UploadThread(Thread):
    def __init__(self, env_name):
        Thread.__init__(self)
        self.env_name = env_name
        self.success = False
        self.output = ""
        
    def run(self):
        try:
            print("Avvio upload per {}...".format(self.env_name))
            process = subprocess.Popen(
                ["pio", "run", "-e", self.env_name, "-t", "upload"],
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                universal_newlines=True
            )
            
            output = []
            for line in process.stdout:
                output.append(line)
                sys.stdout.write("[{}] {}".format(self.env_name, line))
                sys.stdout.flush()
            
            process.wait()
            self.output = "".join(output)
            self.success = process.returncode == 0
        except Exception as e:
            print("Errore durante l'upload di {}: {}".format(self.env_name, str(e)))
            self.success = False

def main():
    print("=== Upload Firmware Parallelo ===")
    
    config = ProjectConfig.get_instance()
    envs = ["esp32-c6-1", "esp32-c6-2"]
    
    threads = []
    for env in envs:
        if env in config.envs():
            t = UploadThread(env)
            threads.append(t)
            t.start()
        else:
            print("Ambiente {} non trovato nel platformio.ini".format(env))
    
    # Attendi il completamento di tutti i thread
    for t in threads:
        t.join()
    
    # Stampa risultati
    print("\n=== RISULTATI UPLOAD ===")
    all_success = True
    for i, t in enumerate(threads):
        env = envs[i]
        if t.success:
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