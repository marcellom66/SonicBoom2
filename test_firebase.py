#!/usr/bin/env python3
# Test di comunicazione con Firebase usando HTTP vs HTTPS
# Per verificare compatibilità con ESP32-C6

import time
import json
import requests
import sys

# Credenziali estratte dal file main.cpp
API_KEY = "AIzaSyBOozIIy2ATFVbs1rOmTSCAV19ULUPrBHc"
# URL base per i test
HTTPS_URL = "https://lampadeconnesse-default-rtdb.europe-west1.firebasedatabase.app"
HTTP_URL = "http://lampadeconnesse-default-rtdb.europe-west1.firebasedatabase.app"

def test_https():
    """Test connessione HTTPS a Firebase"""
    print("\n=== Test HTTPS ===")
    try:
        response = requests.get(f"{HTTPS_URL}/.json?auth={API_KEY}", timeout=10)
        print(f"Status Code: {response.status_code}")
        if response.status_code == 200:
            print("✅ Connessione HTTPS riuscita!")
            data = response.json()
            print(f"Risposta: {str(data)[:100]}...")
            return True
        else:
            print(f"❌ Connessione HTTPS fallita: {response.text}")
            return False
    except Exception as e:
        print(f"❌ Errore HTTPS: {e}")
        return False

def test_http():
    """Test connessione HTTP a Firebase"""
    print("\n=== Test HTTP ===")
    try:
        response = requests.get(f"{HTTP_URL}/.json?auth={API_KEY}", timeout=10)
        print(f"Status Code: {response.status_code}")
        if response.status_code == 200:
            print("✅ Connessione HTTP riuscita!")
            data = response.json()
            print(f"Risposta: {str(data)[:100]}...")
            return True
        else:
            print(f"❌ Connessione HTTP fallita: {response.text}")
            return False
    except Exception as e:
        print(f"❌ Errore HTTP: {e}")
        return False

def test_https_write():
    """Test scrittura HTTPS a Firebase"""
    print("\n=== Test Scrittura HTTPS ===")
    test_data = {"test": "https_test", "timestamp": int(time.time())}
    try:
        response = requests.put(
            f"{HTTPS_URL}/test_http_vs_https/https_test.json?auth={API_KEY}", 
            data=json.dumps(test_data),
            timeout=10
        )
        print(f"Status Code: {response.status_code}")
        if response.status_code == 200:
            print("✅ Scrittura HTTPS riuscita!")
            return True
        else:
            print(f"❌ Scrittura HTTPS fallita: {response.text}")
            return False
    except Exception as e:
        print(f"❌ Errore scrittura HTTPS: {e}")
        return False

def test_http_write():
    """Test scrittura HTTP a Firebase"""
    print("\n=== Test Scrittura HTTP ===")
    test_data = {"test": "http_test", "timestamp": int(time.time())}
    try:
        response = requests.put(
            f"{HTTP_URL}/test_http_vs_https/http_test.json?auth={API_KEY}", 
            data=json.dumps(test_data),
            timeout=10
        )
        print(f"Status Code: {response.status_code}")
        if response.status_code == 200:
            print("✅ Scrittura HTTP riuscita!")
            return True
        else:
            print(f"❌ Scrittura HTTP fallita: {response.text}")
            return False
    except Exception as e:
        print(f"❌ Errore scrittura HTTP: {e}")
        return False

if __name__ == "__main__":
    print("\n🔥 TEST COMUNICAZIONE FIREBASE (HTTP vs HTTPS) 🔥")
    print(f"Database HTTPS: {HTTPS_URL}")
    print(f"Database HTTP:  {HTTP_URL}")
    
    # Test connessione
    https_conn = test_https()
    http_conn = test_http()
    
    # Test scrittura
    https_write = test_https_write()
    http_write = test_http_write()
    
    # Mostra risultati
    print("\n==== RISULTATI DEI TEST ====")
    print(f"Connessione HTTPS: {'✅ OK' if https_conn else '❌ FALLITA'}")
    print(f"Connessione HTTP:  {'✅ OK' if http_conn else '❌ FALLITA'}")
    print(f"Scrittura HTTPS:   {'✅ OK' if https_write else '❌ FALLITA'}")
    print(f"Scrittura HTTP:    {'✅ OK' if http_write else '❌ FALLITA'}")
    
    # Conclusioni
    print("\n==== CONCLUSIONI ====")
    if http_conn and http_write:
        print("✅ Firebase supporta HTTP non sicuro! L'ESP32-C6 dovrebbe funzionare.")
    elif https_conn and https_write:
        print("⚠️ Firebase supporta solo HTTPS da Python.")
        print("   Questo è normale, ma l'ESP32-C6 potrebbe comportarsi diversamente.")
        print("   L'ESP32 utilizza certificati e librerie differenti che potrebbero permettere HTTP.")
    else:
        print("❌ Problemi di connessione con Firebase in generale.")
        print("   Verifica connessione Internet e impostazioni Firebase.") 