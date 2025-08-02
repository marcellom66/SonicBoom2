#!/usr/bin/env python3
# -*- coding: utf-8 -*-

"""
Simulatore Lampada WiFi con accoppiamento Telegram
"""

import time
import random
import threading
import json
import os
from datetime import datetime
from enum import Enum

# Simulazione delle classi e costanti Arduino/ESP32
class WiFiStatus(Enum):
    WL_CONNECTED = 3
    WL_DISCONNECTED = 6

# Simulate ESP32 e Arduino funzioni
class ESP32:
    def __init__(self):
        self.pin_states = {}
        self.led_values = {"red": 0, "green": 0, "blue": 0, "white": 0}
        self.eeprom = {}
        self.wifi_status = WiFiStatus.WL_DISCONNECTED
        
    def digitalRead(self, pin):
        # Simulazione lettura pin digitale (restituisce HIGH o LOW)
        return self.pin_states.get(pin, 1)  # Default HIGH (1)
    
    def digitalWrite(self, pin, value):
        # Simulazione scrittura pin digitale
        self.pin_states[pin] = value
        print("PIN {} impostato a {}".format(pin, 'HIGH' if value else 'LOW'))
    
    def ledcWrite(self, pin, value):
        # Simulazione PWM
        if pin == 4:  # RED_PIN 
            self.led_values["red"] = value
        elif pin == 7:  # GREEN_PIN
            self.led_values["green"] = value
        elif pin == 8:  # BLUE_PIN
            self.led_values["blue"] = value
        elif pin == 2:  # LED singolo
            self.led_values["white"] = value
        
        print("LED su PIN {} impostato a {}".format(pin, value))
    
    def restart(self):
        print("*** RIAVVIO SIMULATO ESP32 ***")
        # Simula riavvio ripulendo stati ma mantenendo EEPROM
        self.pin_states = {}
        self.led_values = {"red": 0, "green": 0, "blue": 0, "white": 0}
        self.wifi_status = WiFiStatus.WL_DISCONNECTED
    
    def getEfuseMac(self):
        # Genera un ID univoco per la lampada (simile al MAC address)
        return "ABC123DEF456"

# Classe simulazione EEPROM
class EEPROM_Class:
    def __init__(self):
        self.memory = {}
        self.size = 512
    
    def begin(self, size):
        self.size = size
        print("EEPROM inizializzata con dimensione {} byte".format(size))
    
    def read(self, address):
        return self.memory.get(address, 0)
    
    def write(self, address, value):
        if address < self.size:
            self.memory[address] = value
        else:
            print("ERRORE: indirizzo EEPROM {} fuori range".format(address))
    
    def commit(self):
        print("EEPROM commit (salvato)")
        return True

# Classe per simulare la comunicazione Telegram
class TelegramBot:
    def __init__(self, token):
        self.token = token
        self.messages = []
        self.paired_lamp = None
        self.my_lamp_id = None
    
    def begin(self):
        print("Bot Telegram inizializzato con token: {}".format(self.token))
        return True
    
    def sendMessage(self, msg, text, keyboard=""):
        recipient = msg.chatId
        print("Telegram: Invio messaggio a {}: {}".format(recipient, text))
        
        # Simula invio a un'altra istanza del simulatore
        if self.paired_lamp:
            # Aggiunta messaggio alla coda dell'altra lampada
            self.paired_lamp.receiveMessage(self.my_lamp_id, text)
        return True
    
    def receiveMessage(self, sender_id, text):
        # Simula ricezione di un messaggio
        msg = TBMessage()
        msg.chatId = sender_id
        msg.text = text
        self.messages.append(msg)
        print("Telegram: Ricevuto messaggio da {}: {}".format(sender_id, text))
    
    def getNewMessage(self, msg_obj):
        if self.messages:
            # Prende il primo messaggio dalla coda e lo elimina
            next_msg = self.messages.pop(0)
            msg_obj.chatId = next_msg.chatId
            msg_obj.text = next_msg.text
            return True
        return False

# Classe per simulare i messaggi Telegram
class TBMessage:
    def __init__(self):
        self.chatId = ""
        self.text = ""

# Costanti di configurazione
BUTTON_PIN = 0
USE_RGB_LED = 1
RED_PIN = 4
GREEN_PIN = 7
BLUE_PIN = 8
LED_PIN = 2
PWM_FREQ = 5000
PWM_RESOLUTION = 8
PWM_MAX_DUTY = 128
BOT_TOKEN = "7609642439:AAFLkYPIyp8UouO5FaKByTO9E1Zq39zxXek"
BOT_CHECK_INTERVAL = 1000  # ms
BOOT_CHECK_DURATION = 3000  # ms
FACTORY_RESET_DURATION = 10000  # ms
BOOT_BLINK_INTERVAL = 200  # ms
MIN_TOGGLE_DURATION = 50  # ms
MAX_TOGGLE_DURATION = 1000  # ms
WIFI_SSID_ADDR = 0
WIFI_PASS_ADDR = 40
WIFI_CONFIG_ADDR = 100
PAIRED_FLAG_ADDR = 150
PAIR_ID_ADDR = 160
EEPROM_SIZE = 512

# Indirizzi di memoria EEPROM simulati
class BootMode(Enum):
    NORMAL_BOOT = 0
    PAIRING_MODE = 1
    FACTORY_RESET = 2

# Classe principale per la simulazione della lampada
class LampadaSimulator:
    def __init__(self, lamp_name="Lampada1"):
        self.lamp_name = lamp_name
        
        # Inizializzazione componenti virtuali
        self.esp32 = ESP32()
        self.eeprom = EEPROM_Class()
        self.eeprom.begin(EEPROM_SIZE)
        
        # Inizializzazione bot Telegram
        self.bot_client = None  # Equivalente a WiFiClientSecure
        self.bot = TelegramBot(BOT_TOKEN)
        
        # Stato lampada
        self.lampState = False
        self.lastButtonState = False
        self.buttonPressStartTime = 0
        self.isConfigured = False
        self.isPaired = False
        self.inPairingMode = False
        self.loversMode = False
        self.handDetected = False
        self.myLampId = str(random.randint(10000000, 99999999))  # ID casuale
        self.pairedLampId = ""
        self.botLastCheckTime = 0
        
        # Inizializza l'EEPROM con valori predefiniti per simulazione
        self.setup_eeprom()
        
        # Thread per simulare input utente
        self.input_thread = None
        self.running = True
        
        print("Lampada '{}' inizializzata con ID: {}".format(self.lamp_name, self.myLampId))
    
    def setup_eeprom(self):
        # Precarica EEPROM con valori di test
        self.writeStringToEEPROM(WIFI_SSID_ADDR, "TestWiFi")
        self.writeStringToEEPROM(WIFI_PASS_ADDR, "password123")
        self.eeprom.write(WIFI_CONFIG_ADDR, 1)  # WiFi configurato
    
    def writeStringToEEPROM(self, start_addr, string_value):
        # Simulazione scrittura stringa in EEPROM
        for i, char in enumerate(string_value):
            self.eeprom.write(start_addr + i, ord(char))
        self.eeprom.write(start_addr + len(string_value), 0)  # Terminatore
        self.eeprom.commit()
    
    def readStringFromEEPROM(self, start_addr, max_length):
        # Simulazione lettura stringa da EEPROM
        result = ""
        for i in range(max_length):
            char = self.eeprom.read(start_addr + i)
            if char == 0:  # Terminatore
                break
            result += chr(char)
        return result
    
    def connectToWiFi(self):
        # Simulazione connessione WiFi
        print("[{}] Tentativo connessione a WiFi...".format(self.lamp_name))
        time.sleep(1)  # Simula ritardo connessione
        
        # 90% probabilità di successo
        if random.random() < 0.9:
            self.esp32.wifi_status = WiFiStatus.WL_CONNECTED
            print("[{}] Connesso a WiFi".format(self.lamp_name))
            return True
        else:
            self.esp32.wifi_status = WiFiStatus.WL_DISCONNECTED
            print("[{}] Connessione WiFi fallita".format(self.lamp_name))
            return False
    
    def setRGBColor(self, red, green, blue):
        # Simulazione impostazione colore RGB
        self.esp32.ledcWrite(RED_PIN, red)
        self.esp32.ledcWrite(GREEN_PIN, green)
        self.esp32.ledcWrite(BLUE_PIN, blue)
        print("[{}] LED impostato a R:{} G:{} B:{}".format(self.lamp_name, red, green, blue))
    
    def setWhite(self, on):
        # Simulazione LED bianco on/off
        if USE_RGB_LED:
            if on:
                self.setRGBColor(PWM_MAX_DUTY, PWM_MAX_DUTY, PWM_MAX_DUTY)
            else:
                self.setRGBColor(0, 0, 0)
        else:
            value = PWM_MAX_DUTY if on else 0
            self.esp32.ledcWrite(LED_PIN, value)
        
        print("[{}] LED {}".format(self.lamp_name, 'ACCESO' if on else 'SPENTO'))
    
    def blinkRGB(self, times, on_duration, off_duration):
        # Simulazione lampeggio LED
        for i in range(times):
            self.setWhite(True)
            time.sleep(on_duration / 1000.0)  # Converti in secondi
            self.setWhite(False)
            time.sleep(off_duration / 1000.0)  # Converti in secondi
    
    def updateLampState(self, state):
        # Aggiorna lo stato della lampada
        self.lampState = state
        
        # Aggiorna LED solo se non in modalità innamorati
        if not self.loversMode:
            self.setWhite(self.lampState)
        
        # Invia aggiornamento alla lampada accoppiata
        if self.isPaired:
            message = "#UPDATE#{}".format('ON' if state else 'OFF')
            self.sendTelegramMessage(message)
        
        print("[{}] Stato lampada aggiornato a {}".format(self.lamp_name, 'ACCESO' if state else 'SPENTO'))
    
    def sendTelegramMessage(self, message):
        # Simulazione invio messaggio Telegram
        if self.isPaired and self.pairedLampId:
            msg = TBMessage()
            msg.chatId = self.pairedLampId
            return self.bot.sendMessage(msg, message, "")
        return False
    
    def checkLoversModeStatus(self):
        # Simulazione controllo stato modalità innamorati
        last_hand_state = self.handDetected
        
        # Simulazione lettura stato mano (button)
        # In una situazione reale questo verrebbe dal sensore capacitivo
        # Qui è simulato
        
        # Se lo stato è cambiato, invia aggiornamento
        if self.handDetected != last_hand_state and self.isPaired:
            last_hand_state = self.handDetected
            
            # Invia aggiornamento stato mano
            message = "#HAND#{}".format('ON' if self.handDetected else 'OFF')
            self.sendTelegramMessage(message)
            
            print("[{}] Stato mano: {}".format(self.lamp_name, 'RILEVATA' if self.handDetected else 'NON RILEVATA'))
            
            # Se mano rimossa e in modalità innamorati, disattiva
            if not self.handDetected and self.loversMode:
                self.loversMode = False
                print("[{}] Modalità innamorati DISATTIVATA (mano rimossa)".format(self.lamp_name))
                
                # Ripristina stato normale
                self.setWhite(self.lampState)
    
    def handleTelegramMessages(self):
        # Simulazione gestione messaggi Telegram
        msg = TBMessage()
        
        if self.bot.getNewMessage(msg):
            chat_id = str(msg.chatId)
            text = msg.text
            print("[{}] Messaggio Telegram: {} da {}".format(self.lamp_name, text, chat_id))
            
            # Gestione richieste di accoppiamento
            if text.startswith("#PAIR_REQ#"):
                # Richiesta accoppiamento: #PAIR_REQ#ID_LAMP_RICHIEDENTE
                requester_id = text.split("#")[2]
                print("[{}] Richiesta accoppiamento da: {}".format(self.lamp_name, requester_id))
                
                # Se non è già accoppiata, accetta
                if not self.isPaired:
                    self.pairedLampId = requester_id
                    self.isPaired = True
                    
                    # Salva in EEPROM
                    self.eeprom.write(PAIRED_FLAG_ADDR, 1)
                    self.writeStringToEEPROM(PAIR_ID_ADDR, self.pairedLampId)
                    
                    # Conferma accoppiamento
                    reply_msg = TBMessage()
                    reply_msg.chatId = requester_id
                    confirm_msg = "#PAIR_CONF#{}".format(self.myLampId)
                    self.bot.sendMessage(reply_msg, confirm_msg, "")
                    
                    print("[{}] Accoppiamento completato con: {}".format(self.lamp_name, self.pairedLampId))
                    self.blinkRGB(3, 300, 300)  # 3 lampeggi conferma
                else:
                    # Rifiuta se già accoppiata
                    reply_msg = TBMessage()
                    reply_msg.chatId = requester_id
                    reject_msg = "#PAIR_REJ#{}".format(self.myLampId)
                    self.bot.sendMessage(reply_msg, reject_msg, "")
                    
                    print("[{}] Richiesta accoppiamento rifiutata (già accoppiata)".format(self.lamp_name))
            
            elif text.startswith("#PAIR_CONF#"):
                # Conferma accoppiamento: #PAIR_CONF#ID_LAMP_ACCETTANTE
                accepter_id = text.split("#")[2]
                
                if self.inPairingMode and not self.isPaired:
                    self.pairedLampId = accepter_id
                    self.isPaired = True
                    self.inPairingMode = False
                    
                    # Salva in EEPROM
                    self.eeprom.write(PAIRED_FLAG_ADDR, 1)
                    self.writeStringToEEPROM(PAIR_ID_ADDR, self.pairedLampId)
                    
                    print("[{}] Accoppiamento confermato con: {}".format(self.lamp_name, self.pairedLampId))
                    self.blinkRGB(3, 300, 300)  # 3 lampeggi conferma
            
            elif text.startswith("#PAIR_REJ#"):
                # Rifiuto accoppiamento: #PAIR_REJ#ID_LAMP_RIFIUTANTE
                self.inPairingMode = False
                print("[{}] Richiesta accoppiamento rifiutata".format(self.lamp_name))
                
                # Lampeggio rifiuto
                if USE_RGB_LED:
                    for j in range(2):
                        self.setRGBColor(PWM_MAX_DUTY, 0, 0)  # Rosso
                        time.sleep(0.5)
                        self.setRGBColor(0, 0, 0)  # Spento
                        time.sleep(0.5)
            
            elif text.startswith("#UNPAIR#"):
                # Rimozione accoppiamento: #UNPAIR#ID_LAMP_SCOLLEGANTE
                unpairer_id = text.split("#")[2]
                
                if self.isPaired and unpairer_id == self.pairedLampId:
                    self.isPaired = False
                    self.pairedLampId = ""
                    
                    # Aggiorna EEPROM
                    self.eeprom.write(PAIRED_FLAG_ADDR, 0)
                    
                    print("[{}] Accoppiamento rimosso da altra lampada".format(self.lamp_name))
                    
                    # Lampeggio notifica
                    if USE_RGB_LED:
                        for j in range(2):
                            self.setRGBColor(PWM_MAX_DUTY, 165, 0)  # Arancione
                            time.sleep(0.5)
                            self.setRGBColor(0, 0, 0)  # Spento
                            time.sleep(0.5)
            
            elif text.startswith("#UPDATE#"):
                # Aggiornamento stato: #UPDATE#STATO
                new_state = text.split("#")[2]
                new_lamp_state = (new_state == "ON")
                
                # Aggiorna stato locale senza reinviare
                self.lampState = new_lamp_state
                
                # Aggiorna LED solo se non in modalità innamorati
                if not self.loversMode:
                    self.setWhite(self.lampState)
                
                print("[{}] Stato lampada aggiornato: {}".format(self.lamp_name, 'ON' if self.lampState else 'OFF'))
            
            elif text.startswith("#HAND#"):
                # Info rilevazione mano: #HAND#STATO
                hand_state = text.split("#")[2]
                other_hand_detected = (hand_state == "ON")
                
                print("[{}] Stato mano altra lampada: {}".format(self.lamp_name, 'RILEVATA' if other_hand_detected else 'NON RILEVATA'))
                
                # Aggiorna modalità innamorati se entrambe le mani rilevate
                if other_hand_detected and self.handDetected:
                    self.loversMode = True
                    print("[{}] Modalità innamorati ATTIVATA".format(self.lamp_name))
                    
                    # Imposta colore rosso per modalità innamorati
                    if USE_RGB_LED:
                        self.setRGBColor(PWM_MAX_DUTY, 0, 0)  # Rosso intenso
                
                elif self.loversMode:
                    # Disattiva modalità innamorati se una lampada non ha più la mano
                    self.loversMode = False
                    print("[{}] Modalità innamorati DISATTIVATA".format(self.lamp_name))
                    
                    # Ripristina stato normale
                    self.setWhite(self.lampState)
            
            # Comandi diretti
            elif text == "/status":
                status = "Stato: {}\n".format('Accesa' if self.lampState else 'Spenta')
                status += "Accoppiata: {}\n".format('Sì' if self.isPaired else 'No')
                if self.isPaired:
                    status += "Con: {}\n".format(self.pairedLampId)
                status += "Modalità innamorati: {}".format('Attiva' if self.loversMode else 'Inattiva')
                
                reply_msg = TBMessage()
                reply_msg.chatId = msg.chatId
                self.bot.sendMessage(reply_msg, status, "")
            
            elif text == "/toggle":
                # Toggle manuale da chat Telegram
                self.updateLampState(not self.lampState)
                
                reply_msg = TBMessage()
                reply_msg.chatId = msg.chatId
                reply_txt = "Lampada {}".format('ACCESA' if self.lampState else 'SPENTA')
                self.bot.sendMessage(reply_msg, reply_txt, "")
    
    def pairWithLampId(self, target_id):
        # Simulazione richiesta accoppiamento
        if self.isPaired:
            print("[{}] Già accoppiata, prima rimuovere l'accoppiamento esistente".format(self.lamp_name))
            return
        
        print("[{}] Tentativo accoppiamento con: {}".format(self.lamp_name, target_id))
        
        # Invia richiesta accoppiamento
        pairing_request = "#PAIR_REQ#{}".format(self.myLampId)
        
        msg = TBMessage()
        msg.chatId = target_id
        
        if self.bot.sendMessage(msg, pairing_request, ""):
            print("[{}] Richiesta inviata, in attesa di risposta...".format(self.lamp_name))
            self.inPairingMode = True
        else:
            print("[{}] Errore nell'invio della richiesta di accoppiamento".format(self.lamp_name))
    
    def removePairing(self):
        # Simulazione rimozione accoppiamento
        if not self.isPaired:
            print("[{}] Non accoppiata, niente da rimuovere".format(self.lamp_name))
            return
        
        # Invia notifica rimozione
        if self.esp32.wifi_status == WiFiStatus.WL_CONNECTED:
            unpair_message = "#UNPAIR#{}".format(self.myLampId)
            msg = TBMessage()
            msg.chatId = self.pairedLampId
            self.bot.sendMessage(msg, unpair_message, "")
        
        # Aggiorna stato locale
        self.eeprom.write(PAIRED_FLAG_ADDR, 0)
        self.isPaired = False
        self.pairedLampId = ""
        
        print("[{}] Accoppiamento rimosso".format(self.lamp_name))
    
    def setup(self):
        # Simulazione Arduino setup()
        print("\n[{}] === Avvio Lampada Connessa con Telegram ===".format(self.lamp_name))
        
        # Simulazione inizializzazione
        print("[{}] Inizializzazione pin...".format(self.lamp_name))
        print("[{}] Inizializzazione LED...".format(self.lamp_name))
        
        # Test LED
        if USE_RGB_LED:
            self.setRGBColor(PWM_MAX_DUTY, 0, 0)  # Rosso
            time.sleep(0.5)
            self.setRGBColor(0, PWM_MAX_DUTY, 0)  # Verde
            time.sleep(0.5)
            self.setRGBColor(0, 0, PWM_MAX_DUTY)  # Blu
            time.sleep(0.5)
            self.setWhite(True)  # Bianco
            time.sleep(0.5)
            self.setWhite(False)  # Spento
        
        # Verifica WiFi configurato
        self.isConfigured = (self.eeprom.read(WIFI_CONFIG_ADDR) == 1)
        print("[{}] WiFi configurato: {}".format(self.lamp_name, 'SI' if self.isConfigured else 'NO'))
        
        if self.isConfigured:
            # Connessione WiFi
            connected = self.connectToWiFi()
            
            if connected:
                # Verifica accoppiamento esistente
                self.isPaired = (self.eeprom.read(PAIRED_FLAG_ADDR) == 1)
                if self.isPaired:
                    self.pairedLampId = self.readStringFromEEPROM(PAIR_ID_ADDR, 40)
                    print("[{}] Lampada accoppiata con: {}".format(self.lamp_name, self.pairedLampId))
                else:
                    print("[{}] Lampada non accoppiata".format(self.lamp_name))
                
                # Test Telegram
                if self.bot.begin():
                    print("[{}] Telegram pronto per invio e ricezione messaggi!".format(self.lamp_name))
                    return True
                else:
                    print("[{}] ATTENZIONE: Telegram non disponibile.".format(self.lamp_name))
                    return False
            else:
                print("[{}] Connessione WiFi fallita".format(self.lamp_name))
                return False
        else:
            print("[{}] WiFi non configurato, avvio portale configurazione...".format(self.lamp_name))
            return False
    
    def loop(self):
        # Simulazione Arduino loop()
        
        # Simulazione gestione server web
        # webServer.handleClient() e dnsServer.processNextRequest()
        
        # Gestione messaggi Telegram
        if self.esp32.wifi_status == WiFiStatus.WL_CONNECTED:
            current_millis = int(time.time() * 1000)
            
            if current_millis - self.botLastCheckTime > BOT_CHECK_INTERVAL:
                self.botLastCheckTime = current_millis
                self.handleTelegramMessages()
            
            # Controllo stato modalità innamorati
            self.checkLoversModeStatus()
        
        # Gestione pulsante (simulata)
        current_button_state = self.esp32.digitalRead(BUTTON_PIN) == 0  # Pulsante attivo low
        
        # Rileva pressione pulsante
        if current_button_state != self.lastButtonState:
            if current_button_state:
                # Pulsante premuto
                self.buttonPressStartTime = int(time.time() * 1000)
            else:
                # Pulsante rilasciato
                press_duration = int(time.time() * 1000) - self.buttonPressStartTime
                
                # Verifica durata pressione
                if press_duration >= MIN_TOGGLE_DURATION and press_duration < MAX_TOGGLE_DURATION:
                    # Pressione breve - toggle lampada
                    self.updateLampState(not self.lampState)
            
            self.lastButtonState = current_button_state
    
    def start_user_input_thread(self):
        # Thread per simulare input utente
        def input_loop():
            while self.running:
                try:
                    cmd = input("\n[{}] Comando (h per aiuto): ".format(self.lamp_name))
                    
                    if cmd == "h" or cmd == "help":
                        print("\nComandi disponibili:")
                        print("- t: Toggle lampada (accendi/spegni)")
                        print("- p <id>: Accoppia con ID specificato")
                        print("- u: Rimuovi accoppiamento")
                        print("- h: Simula touch (mano rilevata)")
                        print("- n: Rimuovi mano")
                        print("- s: Stato attuale")
                        print("- r: Riavvia lampada")
                        print("- q: Esci dal simulatore")
                    
                    elif cmd == "t":
                        # Toggle lampada
                        self.updateLampState(not self.lampState)
                    
                    elif cmd.startswith("p "):
                        # Accoppia con ID
                        target_id = cmd.split(" ")[1].strip()
                        self.pairWithLampId(target_id)
                    
                    elif cmd == "u":
                        # Rimuovi accoppiamento
                        self.removePairing()
                    
                    elif cmd == "h":
                        # Simula touch (mano rilevata)
                        self.handDetected = True
                        # Aggiorna lo stato del pulsante simulato
                        self.esp32.pin_states[BUTTON_PIN] = 0  # LOW = toccato
                        print("[{}] Mano rilevata".format(self.lamp_name))
                        self.checkLoversModeStatus()
                    
                    elif cmd == "n":
                        # Rimuovi mano
                        self.handDetected = False
                        # Aggiorna lo stato del pulsante simulato
                        self.esp32.pin_states[BUTTON_PIN] = 1  # HIGH = non toccato
                        print("[{}] Mano rimossa".format(self.lamp_name))
                        self.checkLoversModeStatus()
                    
                    elif cmd == "s":
                        # Mostra stato
                        print("\n[{}] Stato attuale:".format(self.lamp_name))
                        print("- Lampada: {}".format('ACCESA' if self.lampState else 'SPENTA'))
                        print("- WiFi: {}".format('Connesso' if self.esp32.wifi_status == WiFiStatus.WL_CONNECTED else 'Disconnesso'))
                        print("- ID: {}".format(self.myLampId))
                        print("- Accoppiata: {}".format('SI' if self.isPaired else 'NO'))
                        if self.isPaired:
                            print("- Accoppiata con: {}".format(self.pairedLampId))
                        print("- Modalità innamorati: {}".format('ATTIVA' if self.loversMode else 'INATTIVA'))
                        print("- Mano rilevata: {}".format('SI' if self.handDetected else 'NO'))
                    
                    elif cmd == "r":
                        # Riavvia lampada
                        print("[{}] Riavvio in corso...".format(self.lamp_name))
                        self.esp32.restart()
                        self.setup()
                    
                    elif cmd == "q":
                        # Esci dal simulatore
                        self.running = False
                        print("[{}] Uscita dal simulatore...".format(self.lamp_name))
                        break
                    
                    else:
                        print("[{}] Comando non riconosciuto. Digita 'h' per aiuto.".format(self.lamp_name))
                
                except Exception as e:
                    print("[{}] Errore: {}".format(self.lamp_name, str(e)))
        
        self.input_thread = threading.Thread(target=input_loop)
        self.input_thread.daemon = True
        self.input_thread.start()
    
    def run(self):
        # Esegue il simulatore
        if not self.setup():
            print("[{}] Setup fallito!".format(self.lamp_name))
            return
        
        # Avvia thread per input utente
        self.start_user_input_thread()
        
        # Loop principale
        try:
            while self.running:
                self.loop()
                time.sleep(0.01)  # Piccolo delay come nell'originale
        except KeyboardInterrupt:
            print("\n[{}] Simulatore interrotto dall'utente".format(self.lamp_name))
        finally:
            self.running = False
            if self.input_thread and self.input_thread.is_alive():
                self.input_thread.join(1)


# Classe per simulare più lampade e la loro comunicazione
class MultipleSimulator:
    def __init__(self):
        self.lamps = {}
    
    def create_lamp(self, name):
        # Crea una nuova istanza di lampada
        lamp = LampadaSimulator(name)
        self.lamps[name] = lamp
        
        # Inizializza il bot
        lamp.bot.my_lamp_id = lamp.myLampId
        
        # Collega le lampade tra loro per simulare comunicazione Telegram
        for other_name, other_lamp in self.lamps.items():
            if other_name != name:
                lamp.bot.paired_lamp = other_lamp.bot
                other_lamp.bot.paired_lamp = lamp.bot
        
        return lamp
    
    def run_lamp(self, name):
        # Esegue il simulatore per una lampada specifica
        if name in self.lamps:
            self.lamps[name].run()
        else:
            print("Errore: lampada '{}' non trovata".format(name))
    
    def run_all(self):
        # Esegue tutti i simulatori in thread separati
        threads = []
        
        for name, lamp in self.lamps.items():
            thread = threading.Thread(target=lamp.run)
            thread.daemon = True
            threads.append(thread)
            thread.start()
        
        # Attendi che tutti i thread terminino
        try:
            while True:
                running = False
                for name, lamp in self.lamps.items():
                    if lamp.running:
                        running = True
                if not running:
                    break
                time.sleep(0.1)
        except KeyboardInterrupt:
            print("\nSimulatore interrotto dall'utente")
            for name, lamp in self.lamps.items():
                lamp.running = False
        
        for thread in threads:
            thread.join(1)


# Entry point principale
if __name__ == "__main__":
    print("\n========= SIMULATORE LAMPADA CONNESSA =========")
    print("1. Simulatore lampada singola")
    print("2. Simulatore due lampade accoppiate")
    choice = input("Scegli modalità (1/2): ").strip()
    
    if choice == "1":
        # Modalità lampada singola
        lamp = LampadaSimulator("Lampada")
        lamp.run()
    
    elif choice == "2":
        # Modalità due lampade
        simulator = MultipleSimulator()
        lamp1 = simulator.create_lamp("Lampada1")
        lamp2 = simulator.create_lamp("Lampada2")
        
        # Esegui entrambe le lampade
        simulator.run_all()
    
    else:
        print("Scelta non valida. Uscita.") 