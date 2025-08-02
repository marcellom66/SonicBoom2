# 🔍 TEST DATASHEET: 12V → 1857Ω

## 🎯 **OBIETTIVO DEL TEST**

Verificare che il punto **12V = 1857Ω** del datasheet i7C2W020A120V sia corretto nella nostra interpolazione.

## 📊 **ASPETTATIVE TEORICHE**

### **Calcolo Manuale:**
Per 12V nel segmento 8V-12V:
```cpp
// Segmento 8V-12V: 8V=5666Ω, 12V=1857Ω
float slope = (1857.0f - 5666.0f) / (12.0f - 8.0f); // -952.25 Ω/V
resistance = 5666.0f + slope * (voltage - 8.0f);

// Per 12V:
resistance = 5666 + (-952.25) * (12 - 8)
resistance = 5666 + (-952.25) * 4
resistance = 5666 - 3809
resistance = 1857Ω ✅ ESATTO!
```

## 🔧 **MODIFICA APPLICATA**

```cpp
// *** 🚨 TEST DATASHEET: FORZA SEMPRE 12V → DEVE DARE 1857Ω 🚨 ***
voltage = 12.0f; // FORZA SEMPRE 12V
```

## 📝 **LOG ATTESI**

```
🚨🚨🚨 TEST DATASHEET: QUALSIASI TENSIONE RICHIESTA → 12.000V 🚨🚨🚨
📝 Tensione originale richiesta: X.XXV
🔧 Tensione FORZATA per test: 12.000V
🎯 OBIETTIVO: Verificare 12V → 1857Ω (datasheet i7C2W020A120V)
[MCP] Segmento 8-12V: R=1857Ω (DATASHEET)
[MCP] Formula finale: V=12.000V → R=1857Ω
```

## ✅ **RISULTATO ATTESO**

Se l'interpolazione è corretta, dovresti leggere **esattamente 1857Ω** nei log.

Se leggi un valore diverso, c'è ancora un errore nell'interpolazione o nei punti di riferimento del datasheet. 