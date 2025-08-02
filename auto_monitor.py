'''
Script per avviare automaticamente il monitor seriale dopo l'upload con attesa per il dispositivo
'''

Import("env")
import os
import time
import subprocess

def after_upload(source, target, env):
    """Funzione chiamata dopo l'upload"""
    print("Attendo riavvio del dispositivo USB CDC...")
    
    # Ottieni la porta seriale
    config = env.GetProjectConfig()
    current_env = env["PIOENV"]
    
    # Determina la porta di upload/monitor
    upload_port = config.get("env:" + current_env, "upload_port")
    
    if not upload_port:
        upload_port = env.subst("$UPLOAD_PORT")
    
    if not upload_port:
        print("Porta seriale non specificata!")
        return
    
    # Attendi che il dispositivo si riavvii dopo l'upload
    print(f"Attendo il riavvio dell'ESP32 sulla porta {upload_port}...")
    
    # Aspetta 5 secondi per permettere all'ESP32 di resettarsi
    time.sleep(5)
    
    # Avvia il monitor seriale
    print("Avvio monitor seriale...")
    
    # Comando per avviare il monitor
    if os.name == 'nt':  # Windows
        monitor_cmd = f'platformio device monitor --port {upload_port}'
        subprocess.Popen(monitor_cmd, shell=True)
    else:  # macOS/Linux
        # Utilizziamo exec per sostituire il processo corrente con il monitor
        # e evitare problemi di subprocess su macOS
        os.system(f'platformio device monitor --port {upload_port}')

# Registra callback per dopo l'upload
env.AddPostAction("upload", after_upload) 