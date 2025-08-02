# 🔘 Test Tasti SonicBoom

## 📋 Descrizione

Programma di test semplice per verificare il funzionamento dei tasti KEY1 (GPIO5) e KEY2 (GPIO15) del sistema SonicBoom.

## 🔌 Hardware Richiesto

- **ESP32-C6 DevKit**
- **2 pulsanti** (normalmente aperti)
- **Cavi di collegamento**

## 📐 Schema Collegamento

```
ESP32-C6          Pulsante
--------          --------
GPIO5    -------- KEY1 -------- GND
GPIO15   -------- KEY2 -------- GND
```

**Nota**: Non servono resistenze esterne perché il codice attiva le pull-up interne.

## 🚀 Come Usare il Test

### 1. Compilazione e Upload

```bash
# Opzione A: Usa il file platformio.ini dedicato
pio run -e esp32-c6-test-tasti --target upload

# Opzione B: Sostituisci temporaneamente il main.cpp
cp test_tasti.cpp src/main.cpp
pio run --target upload
```

### 2. Monitoraggio Seriale

```bash
pio device monitor -b 115200
```

## 📊 Output Atteso

Il programma mostrerà:

```
=== TEST TASTI SONIC BOOM ===
GPIO5 (KEY1) e GPIO15 (KEY2)
==============================
✅ Pin configurati:
   KEY1: GPIO5 (INPUT_PULLUP)
   KEY2: GPIO15 (INPUT_PULLUP)

🔘 Logica: Premuto = LOW, Non premuto = HIGH
📊 Premi i tasti per vedere i risultati...

Stato iniziale - KEY1: HIGH (non premuto) | KEY2: HIGH (non premuto)

🔴 KEY1 PREMUTO! (Pressione #1) - GPIO5 = LOW | Tempo: 1234ms
⚪ KEY1 rilasciato - GPIO5 = HIGH | Tempo: 1456ms
🔵 KEY2 PREMUTO! (Pressione #1) - GPIO15 = LOW | Tempo: 2345ms
⚪ KEY2 rilasciato - GPIO15 = HIGH | Tempo: 2567ms
🟡 ENTRAMBI I TASTI PREMUTI INSIEME!

📊 === STATISTICHE ===
KEY1 (GPIO5): 1 pressioni totali
KEY2 (GPIO15): 1 pressioni totali
Stato attuale - KEY1: HIGH | KEY2: HIGH
========================
```

## 🔍 Cosa Verificare

### ✅ Test Positivi
- [ ] I tasti mostrano **HIGH** quando non premuti
- [ ] I tasti mostrano **LOW** quando premuti
- [ ] Il contatore delle pressioni aumenta
- [ ] Il debounce funziona (no pressioni multiple)
- [ ] Le statistiche si aggiornano ogni 10 secondi

### ❌ Problemi Comuni

| **Problema** | **Causa Possibile** | **Soluzione** |
|--------------|---------------------|---------------|
| Sempre LOW | Tasto sempre premuto o cortocircuito | Verifica collegamenti |
| Sempre HIGH | Tasto non collegato o rotto | Verifica continuità |
| Pressioni multiple | Rimbalzi meccanici | Normale, il debounce dovrebbe gestirli |
| Nessun output | Pin non configurati | Verifica che `initUIPins()` sia chiamata |

## 🔧 Personalizzazione

Puoi modificare questi parametri nel codice:

```cpp
const unsigned long DEBOUNCE_DELAY = 200; // Tempo debounce in ms
```

## 🔄 Ritorno al Progetto Principale

Dopo il test, ripristina il file originale:

```bash
# Se hai sostituito main.cpp
git checkout src/main.cpp

# Oppure ricompila con l'environment normale
pio run --target upload
```

## 📝 Note Tecniche

- **Pull-up interne**: Attivate automaticamente con `INPUT_PULLUP`
- **Logica inversa**: Premuto = LOW, Non premuto = HIGH
- **Debounce software**: 200ms per evitare letture multiple
- **Frequenza campionamento**: 100Hz (delay 10ms)

## 🐛 Debug

Se i tasti non funzionano:

1. **Verifica hardware**: Usa un multimetro per testare continuità
2. **Verifica software**: Controlla che `initUIPins()` sia chiamata
3. **Verifica GPIO**: Alcuni pin potrebbero essere riservati
4. **Verifica alimentazione**: ESP32-C6 deve essere alimentato correttamente 