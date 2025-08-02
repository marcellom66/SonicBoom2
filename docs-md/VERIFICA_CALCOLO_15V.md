# 🔍 VERIFICA CALCOLO RESISTENZA 15V

## ❌ **PROBLEMA IDENTIFICATO**

Hai **perfettamente ragione**! C'era una discrepanza critica:

- **Datasheet i7C2W020A120V**: 15V → **1000Ω**
- **Interpolazione codice vecchio**: 15V → **1250Ω**
- **DIFFERENZA**: **250Ω** che causa tensioni errate!

## ✅ **CORREZIONE APPLICATA**

### **Prima (SBAGLIATO):**
```cpp
// Basata su punti sbagliati:
// 8V=5689Ω, 10V=2909Ω, 12V=1809Ω
// Risultato: 15V → 1250Ω
```

### **Dopo (CORRETTO):**
```cpp
// PUNTI CORRETTI DAL DATASHEET i7C2W020A120V:
// 8.0V → 5666Ω
// 12.0V → 1857Ω  
// 15.0V → 1000Ω  (CRITICO!)
// 18.0V → 538Ω
// 24.0V → 52Ω
```

## 📊 **NUOVA INTERPOLAZIONE SEGMENTATA**

### **Segmento 12V-15V:**
```cpp
// 12V=1857Ω, 15V=1000Ω
float slope = (1000.0f - 1857.0f) / (15.0f - 12.0f); // -285.67 Ω/V
resistance = 1857.0f + slope * (voltage - 12.0f);
```

### **Verifica Calcolo 15V:**
```
resistance = 1857 + (-285.67) * (15 - 12)
resistance = 1857 + (-285.67) * 3  
resistance = 1857 - 857
resistance = 1000Ω ✅
```

## 🎯 **IMPATTO SUL TEST**

Ora con il test fisso a 15V:
- **Prima**: MCP riceveva ~1250Ω → Tensione effettiva ~14.2V
- **Ora**: MCP riceve **1000Ω** → Tensione effettiva **15.0V** esatti

Questo dovrebbe **finalmente** dare il gap sufficiente per verificare se il diodo trasferisce energia! 