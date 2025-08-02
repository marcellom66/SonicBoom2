Import("env")
import os
import shutil

def copy_firmware(source, target, env):
    # Crea la directory build se non esiste
    build_dir = os.path.join(env.subst("$PROJECT_DIR"), "build")
    if not os.path.exists(build_dir):
        os.makedirs(build_dir)
    
    # Percorso del firmware compilato
    firmware_path = os.path.join(env.subst("$BUILD_DIR"), "firmware.bin")
    
    # Percorso di destinazione nella sottodirectory build
    dest_path = os.path.join(build_dir, "firmware.bin")
    
    # Crea anche una copia con timestamp per mantenere le versioni precedenti
    from datetime import datetime
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    versioned_path = os.path.join(build_dir, f"firmware_{timestamp}.bin")
    
    # Copia i file
    print(f"Copio firmware in: {dest_path}")
    shutil.copy(firmware_path, dest_path)
    
    print(f"Copio firmware con timestamp in: {versioned_path}")
    shutil.copy(firmware_path, versioned_path)
    
    # Ottieni la dimensione del file
    size_bytes = os.path.getsize(firmware_path)
    size_kb = size_bytes / 1024
    size_mb = size_kb / 1024
    
    print(f"Dimensione firmware: {size_bytes} bytes ({size_kb:.2f} KB, {size_mb:.2f} MB)")
    
    # Crea un file manifest con informazioni sul firmware
    manifest_path = os.path.join(build_dir, "firmware_info.txt")
    with open(manifest_path, "w") as f:
        f.write(f"Firmware compilato il: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}\n")
        f.write(f"Nome file: firmware_{timestamp}.bin\n")
        f.write(f"Dimensione: {size_bytes} bytes ({size_kb:.2f} KB, {size_mb:.2f} MB)\n")
        f.write(f"Percorso: {versioned_path}\n")
        f.write("Pronto per aggiornamento OTA\n")

env.AddPostAction("$BUILD_DIR/firmware.bin", copy_firmware) 