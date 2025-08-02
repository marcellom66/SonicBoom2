# 🔘 Test Tasti Integrato - SonicBoom

## 📋 Comando Aggiunto

Ho aggiunto il comando **`test_tasti`** direttamente nel programma principale del SonicBoom. Ora puoi testare i tasti senza dover cambiare codice!

## 🚀 Come Usare

### 1. Carica il Firmware Aggiornato
```bash
pio run --target upload
```

### 2. Apri il Monitor Seriale
```bash
pio device monitor -b 115200
```

### 3. Avvia il Test
Nel monitor seriale, digita:
```
test_tasti
```

## 📊 Cosa Vedrai

Il test mostrerà:

```
🔘 === TEST TASTI INTERATTIVO ===
GPIO5 (KEY1) e GPIO15 (KEY2)
Premi 'q' per uscire dal test
================================

Stato iniziale - KEY1: HIGH (non premuto) | KEY2: HIGH (non premuto)

🔴 KEY1 PREMUTO! (Pressione #1) - GPIO5 = LOW | Tempo: 1234ms
⚪ KEY1 rilasciato - GPIO5 = HIGH | Tempo: 1456ms
🔵 KEY2 PREMUTO! (Pressione #1) - GPIO15 = LOW | Tempo: 2345ms
⚪ KEY2 rilasciato - GPIO15 = HIGH | Tempo: 2567ms
🟡 ENTRAMBI I TASTI PREMUTI INSIEME!

📊 === STATISTICHE TEST ===
KEY1 (GPIO5): 1 pressioni totali
KEY2 (GPIO15): 1 pressioni totali
Stato attuale - KEY1: HIGH | KEY2: HIGH
Tempo test: 15 secondi
==========================
```

## 🎮 Funzionalità del Test

### ✅ Cosa Testa
- **Stato iniziale**: Verifica che i tasti siano HIGH quando non premuti
- **Pressioni singole**: Rileva ogni pressione di KEY1 e KEY2
- **Rilasci**: Rileva quando i tasti vengono rilasciati
- **Pressioni simultanee**: Rileva quando entrambi i tasti sono premuti insieme
- **Contatori**: Conta il numero totale di pressioni per ogni tasto
- **Timing**: Mostra il tempo relativo di ogni evento
- **Statistiche**: Mostra statistiche ogni 5 secondi

### 🔧 Controlli
- **Premi 'q'**: Esce dal test e torna al programma normale
- **Statistiche automatiche**: Ogni 5 secondi mostra un riepilogo
- **Test continuo**: Il test continua finché non premi 'q'

## 🔌 Collegamento Hardware

Assicurati che i tasti siano collegati correttamente:

```
ESP32-C6          Pulsante
--------          --------
GPIO5    -------- KEY1 -------- GND
GPIO15   -------- KEY2 -------- GND
```

## 📝 Altri Comandi Disponibili

Per vedere tutti i comandi disponibili, digita:
```
help
```

Il comando `test_tasti` è ora elencato nella sezione dei comandi disponibili.

## 🔍 Diagnosi Problemi

### ✅ Se i Tasti Funzionano
Vedrai:
- Stato iniziale: `HIGH (non premuto)`
- Pressioni: `LOW` quando premi
- Rilasci: `HIGH` quando rilasci
- Contatori che aumentano

### ❌ Se i Tasti Non Funzionano
Potresti vedere:
- **Sempre LOW**: Tasto sempre premuto o cortocircuito
- **Sempre HIGH**: Tasto non collegato o rotto
- **Nessun cambiamento**: Pin non configurati o hardware difettoso

## 🔄 Ritorno al Programma Normale

Dopo aver premuto 'q', il test termina e il programma torna al funzionamento normale. Puoi continuare a usare tutti gli altri comandi seriali.

## 🎯 Vantaggi di Questo Approccio

- ✅ **Integrato**: Non devi cambiare codice
- ✅ **Interattivo**: Controllo in tempo reale
- ✅ **Completo**: Testa tutte le funzionalità
- ✅ **Reversibile**: Torna al programma normale facilmente
- ✅ **Statistiche**: Dati dettagliati sul funzionamento 