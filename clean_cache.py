import os
import shutil
import platform

Import("env")

def clean_cache(source, target, env):
    print("Script clean_cache.py modificato per mantenere la cache di build...")
    
    # Invece di eliminare la cache, creiamo un file per segnalare che è in uso
    pio_dir = os.path.join(os.getcwd(), ".pio")
    
    # Crea un file di stato nella directory .pio
    cache_status = os.path.join(pio_dir, "cache_enabled")
    
    with open(cache_status, "w") as f:
        f.write("Build cache enabled for faster compilation\n")
    
    print("Build cache mantenuta per compilazioni incrementali più veloci")
    print("Per una pulizia completa, usare 'pio run -t clean'")

# Registra la funzione come un target custom invece di una pre-action
env.AlwaysBuild(env.Alias("clean_all", None, clean_cache)) 