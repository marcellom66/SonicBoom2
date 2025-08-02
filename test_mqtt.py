#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import paho.mqtt.client as mqtt
import time
import logging
import os
from datetime import datetime

# Configurazione del logger
logging.basicConfig(
    level=logging.INFO,
    format='%(asctime)s - %(message)s',
    datefmt='%H:%M:%S.%f'
)

logger = logging.getLogger(__name__)

# Crea un file di log
log_file = "mqtt_traffic_log.txt"
file_handler = logging.FileHandler(log_file, mode='w')
file_handler.setFormatter(logging.Formatter('%(asctime)s.%(msecs)03d | %(message)s', '%H:%M:%S'))
logger.addHandler(file_handler)

# Variabili per la statistica
message_count = 0

# Callback quando il client riceve una risposta CONNACK dal server
def on_connect(client, userdata, flags, rc):
    print(f"Connesso al broker con codice: {rc}")
    logger.info(f"Connesso al broker con codice: {rc}")
    
    # Sottoscrizione a tutti i topic delle lampade
    client.subscribe("lampada/#")
    print("Sottoscritto al topic: lampada/#")

    # Sottoscrizione a tutti i topic (per catturare eventuali comandi da altre fonti)
    client.subscribe("#")
    print("Sottoscritto a tutti i topic: #")

# Callback per messaggi ricevuti
def on_message(client, userdata, msg):
    global message_count
    message_count += 1
    
    # Formatta e stampa il messaggio
    payload = msg.payload.decode('utf-8')
    retain_flag = "True" if msg.retain else "False"
    qos_value = msg.qos
    
    print(f"Topic: {msg.topic} | Payload: {payload} | QoS: {qos_value} | Retain: {retain_flag}")
    logger.info(f"{msg.topic} | {payload} | QoS: {qos_value} | Retain: {retain_flag}")

# Callback per la disconnessione
def on_disconnect(client, userdata, rc):
    if rc != 0:
        print(f"Disconnessione inaspettata con codice: {rc}")
        logger.info(f"Disconnessione inaspettata con codice: {rc}")
    else:
        print("Disconnesso normalmente")
        logger.info("Disconnesso normalmente")

# Funzione principale
def main():
    # Crea un client MQTT
    client = mqtt.Client(client_id="monitor_client_" + str(int(time.time())))
    
    # Imposta i callback
    client.on_connect = on_connect
    client.on_message = on_message
    client.on_disconnect = on_disconnect
    
    # Connetti al broker
    print("Connessione al broker MQTT...")
    client.connect("broker.emqx.io", 1883, 60)
    
    # Avvia il loop in un thread separato
    client.loop_start()
    
    print("Monitoraggio del traffico MQTT in corso per 60 secondi...")
    logger.info("--- INIZIO MONITORAGGIO TRAFFICO MQTT ---")
    logger.info("Topic | Payload | QoS | Retain")
    
    # Attendi per 60 secondi
    time.sleep(60)
    
    # Ferma il loop e disconnetti
    client.loop_stop()
    client.disconnect()
    
    # Mostra statistiche
    print(f"\nMonitoraggio completato. Messaggi totali: {message_count}")
    print(f"Log salvato in: {os.path.abspath(log_file)}")
    logger.info(f"--- FINE MONITORAGGIO ({message_count} messaggi) ---")

if __name__ == "__main__":
    main() 