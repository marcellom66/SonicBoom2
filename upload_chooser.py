#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import os
import sys
import subprocess
import glob
import re
import tempfile
import shutil
import platform
import serial.tools.list_ports

# Rileva se stiamo eseguendo su macOS con CPU Apple Silicon (M1/M2)
IS_MACOS_ARM = platform.system() == "Darwin" and platform.machine().startswith(("arm", "aarch"))

# Controlla se siamo su macOS con Apple Silicon
if IS_MACOS_ARM:
    print("Rilevato macOS con Apple Silicon (M1/M2/M3)")
    # Imposta variabili d'ambiente per evitare problemi con xcrun
    os.environ["ARCHFLAGS"] = "-arch arm64"
    # Usa il percorso SDK direttamente se xcrun non funziona
    if "SDKROOT" not in os.environ:
        try:
            sdk_path = subprocess.check_output(["xcrun", "--show-sdk-path"], stderr=subprocess.DEVNULL).decode().strip()
            os.environ["SDKROOT"] = sdk_path
        except:
            os.environ["SDKROOT"] = "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk"

def find_pio_command():
    """Trova il comando pio nel sistema"""
    pio_paths = []
    
    # Aggiungi percorsi specifici per macOS Apple Silicon
    if IS_MACOS_ARM:
        pio_paths.extend([
            "/opt/homebrew/bin/pio",
            os.path.expanduser("~/.platformio/penv/bin/pio"),
        ])
    
    # Aggiungi percorsi standard
    pio_paths.extend([
        "/usr/local/bin/pio",
        "/usr/bin/pio",
        os.path.expanduser("~/.platformio/penv/bin/pio"),
        os.path.expanduser("~/Library/Python/3.10/bin/pio"),  # macOS specifico
        os.path.expanduser("~/Library/Python/3.9/bin/pio"),   # macOS specifico
        os.path.expanduser("~/Library/Python/3.8/bin/pio"),   # macOS specifico
        "pio"  # cerca nel PATH come fallback
    ])
    
    for path in pio_paths:
        if os.path.exists(path) or path == "pio":
            print("Trovato pio in: {}".format(path))
            return path
    
    # Se non troviamo pio, return None per gestire l'errore
    return None

def get_available_environments():
    """Estrae gli ambienti disponibili dal platformio.ini"""
    environments = []
    
    try:
        with open("platformio.ini", "r") as f:
            content = f.read()
            
        # Cerca tutte le sezioni [env:xyz]
        env_sections = re.findall(r'\[env:([^\]]+)\]', content)
        environments = [env for env in env_sections if 'esp' in env.lower()]
    except Exception as e:
        print("Errore nella lettura del platformio.ini: {}".format(e))
    
    return environments

def get_connected_boards():
    """Ottiene un elenco delle schede attualmente connesse via USB/seriale"""
    connected_boards = []
    
    try:
        # Trova il percorso completo di 'pio'
        pio_command = find_pio_command()
        
        if not pio_command:
            print("ERRORE: Impossibile trovare il comando 'pio'. Assicurati che PlatformIO sia installato.")
            
            # Su macOS, tenta un approccio alternativo usando ls
            if platform.system() == "Darwin":
                print("Tentativo alternativo usando ls per macOS...")
                try:
                    ls_output = subprocess.check_output(["ls", "-l", "/dev/cu.*"], stderr=subprocess.STDOUT, universal_newlines=True)
                    lines = ls_output.split('\n')
                    for line in lines:
                        if "usbmodem" in line.lower():
                            parts = line.split()
                            if len(parts) >= 10:
                                port = "/dev/" + parts[-1].split("/")[-1]
                                connected_boards.append({
                                    'port': port,
                                    'description': port + " (rilevato tramite ls)"
                                })
                    
                    if connected_boards:
                        print("Trovate schede usando metodo alternativo!")
                        return connected_boards
                except Exception as e:
                    print("Metodo alternativo fallito: {}".format(e))
            
            return []
        
        print("Utilizzo comando PlatformIO: {}".format(pio_command))
        
        # Esegui il comando pio device list con timeout di 10 secondi
        try:
            process = subprocess.Popen([pio_command, "device", "list"], 
                             stdout=subprocess.PIPE, 
                             stderr=subprocess.PIPE,
                             universal_newlines=True)
            
            # Aggiungi un timeout di 10 secondi per evitare blocchi
            import signal
            
            def timeout_handler(signum, frame):
                process.kill()
                raise TimeoutError("Timeout durante l'esecuzione di 'pio device list'")
            
            # Imposta il gestore di timeout
            if platform.system() != "Windows":  # signal.SIGALRM non è disponibile su Windows
                signal.signal(signal.SIGALRM, timeout_handler)
                signal.alarm(10)  # 10 secondi di timeout
            
            output, error = process.communicate()
            
            # Disattiva il timeout
            if platform.system() != "Windows":
                signal.alarm(0)
            
            if process.returncode != 0:
                print("Errore nell'esecuzione di 'pio device list': {}".format(error))
                return []
        except TimeoutError as e:
            print(str(e))
            return []
        except Exception as e:
            print("Errore durante l'esecuzione del comando: {}".format(e))
            return []
        
        # Cerca tutte le righe che contengono /dev/ ed eventuali descrizioni
        lines = output.split('\n')
        for i, line in enumerate(lines):
            # Cerca linee che contengono percorsi di dispositivi
            match = re.search(r'(/dev/[^ \n]+)', line)
            if match:
                port = match.group(1)
                
                # Se contiene usbmodem, è quasi sicuramente una scheda ESP
                is_esp = False
                description = line.strip()
                
                # Cerca termini correlati a ESP/Espressif nella linea corrente e successive
                if any(term in line.lower() for term in ["esp", "espressif", "jtag", "serial"]):
                    is_esp = True
                elif "usbmodem" in port.lower():
                    is_esp = True
                    if i+1 < len(lines) and not lines[i+1].strip().startswith("/"):
                        description += " " + lines[i+1].strip()
                
                if is_esp:
                    connected_boards.append({
                        'port': port,
                        'description': description
                    })
        
        # Se non è stata trovata nessuna scheda, ma siamo su macOS, tenta un approccio alternativo
        if not connected_boards and platform.system() == "Darwin":
            print("Nessuna scheda trovata con PlatformIO, provando con approccio alternativo...")
            try:
                ls_output = subprocess.check_output(["ls", "-l", "/dev/cu.*"], stderr=subprocess.STDOUT, universal_newlines=True)
                lines = ls_output.split('\n')
                for line in lines:
                    if "usbmodem" in line.lower():
                        parts = line.split()
                        if len(parts) >= 10:
                            port = "/dev/" + parts[-1].split("/")[-1]
                            connected_boards.append({
                                'port': port,
                                'description': port + " (rilevato tramite ls)"
                            })
            except Exception as e:
                print("Metodo alternativo fallito: {}".format(e))
    except Exception as e:
        print("Errore nell'elenco dei dispositivi: {}".format(e))
        import traceback
        traceback.print_exc()  # Stampa il traceback completo per il debug
    
    return connected_boards

def choose_board(connected_boards):
    """Mostra un menu per scegliere la scheda su cui caricare il firmware"""
    if not connected_boards:
        print("Nessuna scheda ESP rilevata! Verifica le connessioni USB.")
        return None
    
    print("\n=== SCHEDE DISPONIBILI ===")
    for i, board in enumerate(connected_boards, 1):
        print("{}. {} - {}".format(i, board['port'], board['description']))
    
    # Aggiungi opzione per tutte le schede se ce ne sono più di una
    if len(connected_boards) > 1:
        print("{}. TUTTE LE SCHEDE".format(len(connected_boards) + 1))
        print("{}. Esci".format(len(connected_boards) + 2))
        max_choice = len(connected_boards) + 2
    else:
        print("{}. Esci".format(len(connected_boards) + 1))
        max_choice = len(connected_boards) + 1
    
    try:
        choice = int(input("\nSeleziona una scheda da aggiornare [1-{}]: ".format(max_choice)))
        
        if choice < 1 or choice > max_choice:
            print("Scelta non valida")
            return None
        
        # Esci
        if choice == max_choice or (len(connected_boards) <= 1 and choice == max_choice):
            print("Operazione annullata")
            return None
        
        # Tutte le schede
        if len(connected_boards) > 1 and choice == len(connected_boards) + 1:
            return [board['port'] for board in connected_boards]
        
        # Scheda specifica
        return connected_boards[choice - 1]['port']
    except ValueError:
        print("Inserisci un numero valido")
        return None
    except KeyboardInterrupt:
        print("\nOperazione annullata")
        return None

def update_platformio_ini(port):
    """Aggiorna temporaneamente il file platformio.ini con la porta selezionata"""
    try:
        # Leggi il contenuto attuale
        with open("platformio.ini", "r") as f:
            content = f.read()
        
        # Crea un backup del file originale
        with open("platformio.ini.bak", "w") as f:
            f.write(content)
        
        # Rimuovi eventuali impostazioni di porta esistenti
        content = re.sub(r'upload_port\s*=\s*[^\n]+\n', '', content)
        content = re.sub(r'monitor_port\s*=\s*[^\n]+\n', '', content)
        
        # Trova tutte le sezioni [env:esp32-*]
        esp32_sections = re.findall(r'(\[env:esp32[^\]]*\])', content)
        
        # Per ogni sezione ESP32, aggiungi la porta
        for section in esp32_sections:
            # Cerca se la sezione esiste nel contenuto
            section_start = content.find(section)
            if section_start != -1:
                # Trova la fine della sezione (prossima sezione o fine file)
                next_section = re.search(r'\[env:', content[section_start + len(section):])
                if next_section:
                    section_end = section_start + len(section) + next_section.start()
                else:
                    section_end = len(content)
                
                # Aggiunge la porta alla fine della sezione
                port_config = "upload_port = {}\nmonitor_port = {}\n".format(port, port)
                content = content[:section_end] + port_config + content[section_end:]
        
        # Scrivi il contenuto aggiornato nel file
        with open("platformio.ini", "w") as f:
            f.write(content)
        
        return True
    except Exception as e:
        print("Errore nell'aggiornamento di platformio.ini: {}".format(e))
        # Ripristina dal backup se c'è stato un errore
        try:
            if os.path.exists("platformio.ini.bak"):
                shutil.copy("platformio.ini.bak", "platformio.ini")
                print("Ripristinato platformio.ini dal backup")
        except:
            pass
        return False

def restore_platformio_ini():
    """Ripristina il file platformio.ini originale"""
    try:
        if os.path.exists("platformio.ini.bak"):
            shutil.copy("platformio.ini.bak", "platformio.ini")
            os.remove("platformio.ini.bak")
            return True
    except Exception as e:
        print("Errore nel ripristino di platformio.ini: {}".format(e))
    return False

def upload_firmware(ports, env="esp32-c6"):
    """Esegue l'upload del firmware per la porta specificata"""
    success = False
    
    # Trova il comando pio
    pio_command = find_pio_command()
    if not pio_command:
        print("ERRORE: Impossibile trovare il comando 'pio'. Assicurati che PlatformIO sia installato.")
        return False
    
    # Prepara l'ambiente per evitare problemi con xcrun su Apple Silicon
    env_vars = os.environ.copy()
    if IS_MACOS_ARM:
        env_vars["ARCHFLAGS"] = "-arch arm64"
        if "SDKROOT" not in env_vars:
            env_vars["SDKROOT"] = "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk"
        print("Impostazioni ambiente per Apple Silicon configurate")
    
    if isinstance(ports, list):
        # Upload su tutte le schede
        print("\nAvvio upload su tutte le schede connesse...")
        all_success = True
        for port in ports:
            print("\n=== UPLOAD SU {} ===".format(port))
            if update_platformio_ini(port):
                cmd = [pio_command, "run", "-e", env, "-t", "upload"]
                print("Esecuzione comando: {}".format(" ".join(cmd)))
                
                # Esegui con le variabili d'ambiente modificate
                try:
                    result = subprocess.call(cmd, env=env_vars)
                    port_success = (result == 0)
                    if not port_success:
                        all_success = False
                        print("ERRORE: Upload su {} fallito".format(port))
                except Exception as e:
                    all_success = False
                    print("ERRORE durante l'esecuzione del comando: {}".format(e))
            else:
                all_success = False
                print("ERRORE: Impossibile aggiornare platformio.ini per {}".format(port))
        
        success = all_success
    else:
        # Upload su una scheda specifica
        print("\nAvvio upload su {}...".format(ports))
        if update_platformio_ini(ports):
            cmd = [pio_command, "run", "-e", env, "-t", "upload"]
            print("Esecuzione comando: {}".format(" ".join(cmd)))
            
            # Esegui con le variabili d'ambiente modificate
            try:
                result = subprocess.call(cmd, env=env_vars)
                success = (result == 0)
                if not success:
                    print("ERRORE: Upload su {} fallito".format(ports))
            except Exception as e:
                success = False
                print("ERRORE durante l'esecuzione del comando: {}".format(e))
        else:
            print("ERRORE: Impossibile aggiornare platformio.ini per {}".format(ports))
    
    # Ripristina il file originale in ogni caso
    restore_platformio_ini()
    return success

def main():
    print("=== UPLOAD FIRMWARE ESP ===")
    
    # Ottieni gli ambienti disponibili
    environments = get_available_environments()
    
    if not environments:
        print("Nessun ambiente ESP trovato in platformio.ini")
        sys.exit(1)
    
    # Ottieni le schede connesse
    connected_boards = get_connected_boards()
    
    # Mostra le schede disponibili nell'output
    if connected_boards:
        print("\nSchede Espressif rilevate:")
        for board in connected_boards:
            print(" - {} - {}".format(board['port'], board['description']))
    else:
        print("\nNessuna scheda Espressif rilevata. Verifica connessioni USB.")
        sys.exit(1)
    
    # Scegli la scheda
    selected_port = choose_board(connected_boards)
    
    if selected_port:
        # Determina quale ambiente usare
        env_to_use = "esp32-c6" if "esp32-c6" in environments else environments[0]
        
        # Esegui l'upload
        success = upload_firmware(selected_port, env_to_use)
        if success:
            print("\n=== UPLOAD COMPLETATO CON SUCCESSO ===")
            sys.exit(0)  # Esci con successo (0)
        else:
            print("\n=== UPLOAD FALLITO ===")
            sys.exit(1)  # Esci con errore (1)
    else:
        print("\nOperazione annullata dall'utente")
        sys.exit(1)  # Esci con errore (1)

if __name__ == "__main__":
    main() 