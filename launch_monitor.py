Import("env")
import subprocess

def post_firmware_upload(source, target, env):
    print("==========================================")
    print("Avvio automatico del monitor seriale...")
    print("==========================================")
    
    try:
        # Avvia il monitor seriale in modalità non bloccante
        subprocess.Popen(["platformio", "device", "monitor"])
        print("Monitor seriale avviato con successo!")
    except Exception as e:
        print("Errore nell'avvio del monitor seriale:", str(e))

# Registra il callback dopo l'upload
env.AddPostAction("upload", post_firmware_upload)
