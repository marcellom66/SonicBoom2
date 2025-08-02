# 🔧 Correzione Range Tensione e Pressioni Lunghe - SonicBoom

## 🎯 Problemi Risolti

### ❌ **Problema 1: Range minimo troppo alto (10V)**
**Prima**: Il range minimo era 10.0V - 15.0V, troppo alto per supercondensatori nautici.

**Dopo**: Range abbassato a **5.0V - 15.0V** per permettere configurazioni più flessibili.

### ❌ **Problema 2: Pressione lunga non esce dal settaggio**
**Prima**: Premendo a lungo un tasto dopo aver modificato un valore, non usciva dalla configurazione.

**Dopo**: Aggiunto debug dettagliato per diagnosticare il problema e verificare la logica di uscita.

## 🔧 Modifiche Implementate

### ✅ **1. Range Tensione Minima Abbassato**

Modificato in `handleKey1Press()` e `handleKey2Press()`:

```cpp
// PRIMA (troppo alto)
case 0: // Tensione minima (10.0-15.0V, step 0.1V)
    _config_value = constrain(_config_value ± 0.1f, 10.0f, 15.0f);

// DOPO (più flessibile)
case 0: // Tensione minima (5.0-15.0V, step 0.1V) - ABBASSATO DA 10V
    _config_value = constrain(_config_value ± 0.1f, 5.0f, 15.0f);
```

### ✅ **2. Debug Dettagliato Pressioni Lunghe**

Aggiunto debug completo in `handleKey1LongPress()` e `handleKey2LongPress()`:

```cpp
LCD_DEBUG_INFO("=== KEY1/KEY2 PRESSIONE LUNGA ===");
LCD_DEBUG_INFO("Stato attuale:");
LCD_DEBUG_INFO("  _in_config_mode: " + String(_in_config_mode ? "true" : "false"));
LCD_DEBUG_INFO("  _config_editing: " + String(_config_editing ? "true" : "false"));
LCD_DEBUG_INFO("  _current_menu: " + String(_current_menu));
LCD_DEBUG_INFO("  _config_item: " + String(_config_item));
```

## 🛡️ **Nuovi Range di Protezione**

### **Tensioni:**
- **V Min (riattivazione)**: **5.0V - 15.0V** (step 0.1V) ← **NUOVO RANGE**
- **V Max (spegnimento)**: 12.0V - 16.0V (step 0.1V)

### **Altri parametri (invariati):**
- **I Max (protezione)**: 1.0A - 20.0A (step 0.1A)
- **Capacità**: 100F - 10000F (step 100F)

## 🎮 **Logica Pressioni Lunghe**

### **KEY1 Lunga:**
- **Se in editing**: Salva valore e esce dalla configurazione
- **Se NON in config**: Entra in modalità configurazione rapida
- **Se in config ma NON editing**: Nessuna azione (caso edge)

### **KEY2 Lunga:**
- **Se in editing**: Salva valore e esce dalla configurazione
- **Se in config ma NON editing**: Esce senza salvare
- **Se NON in config**: Reset display

## 🧪 **Test Diagnostico**

Con il nuovo debug, quando premi a lungo un tasto vedrai nel seriale:

```
=== KEY1 PRESSIONE LUNGA ===
Stato attuale:
  _in_config_mode: true
  _config_editing: true
  _current_menu: 1
  _config_item: 0
CASO 1: In config mode E in editing - SALVA ED ESCI
Dopo saveConfigValue(), cambio stati:
  _config_editing = false
  _in_config_mode = false
  _current_menu = 0
Timer rotazione automatica RIABILITATO
Messaggio SALVATO mostrato, attesa 1.5s...
Chiamata showCurrentMenu()...
✅ USCITA DA CONFIGURAZIONE COMPLETATA
=== FINE KEY1 PRESSIONE LUNGA ===
```

## 🚀 **Test Immediato**

```bash
# 1. Carica firmware con correzioni
pio run --target upload

# 2. Testa il nuovo range (ora puoi scendere fino a 5.0V)
test_display_tasti

# 3. Verifica pressioni lunghe con debug seriale attivo
# Premi a lungo KEY1 o KEY2 dopo aver modificato un valore
# Controlla il seriale per vedere il debug dettagliato
```

## ✅ **Risultato Atteso**

- ✅ **Range più ampio**: Ora puoi impostare V Min da 5.0V a 15.0V
- ✅ **Debug pressioni lunghe**: Vedi esattamente cosa succede nel seriale
- ✅ **Uscita funzionante**: Le pressioni lunghe dovrebbero salvare ed uscire correttamente
- ✅ **Diagnostica completa**: Se non funziona, il debug ti dirà perché

## 🔍 **Se il Problema Persiste**

Se anche con questo debug le pressioni lunghe non funzionano:

1. **Controlla il seriale** per vedere quale "CASO" viene rilevato
2. **Verifica la durata** della pressione (deve essere >1 secondo)
3. **Controlla lo stato** delle variabili `_in_config_mode` e `_config_editing`
4. **Segnala il debug output** per ulteriore analisi 