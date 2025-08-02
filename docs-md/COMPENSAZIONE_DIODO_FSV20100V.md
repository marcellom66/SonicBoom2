# 🔧 COMPENSAZIONE DIODO FSV20100V

## 🎯 **PROBLEMA IDENTIFICATO**

Il sistema **non aveva un diodo bruciato**! C'è un **diodo FSV20100V** in serie che causa una caduta di tensione non compensata:

- **DC/DC impostato**: 15.000V
- **Tensione misurata**: 14.441V  
- **Caduta diodo**: **559mV**

## ⚡ **CARATTERISTICHE FSV20100V**

Il diodo Schottky FSV20100V ha:
- **Tensione diretta (Vf)**: 0.5-0.7V tipica
- **Corrente massima**: 20A
- **Tensione inversa**: 100V
- **Caduta varia** con la corrente (più corrente = più caduta)

## 🔧 **SOLUZIONE IMPLEMENTATA**

### **Compensazione Automatica:**
```cpp
// *** 🔧 COMPENSAZIONE AUTOMATICA CADUTA DIODO FSV20100V 🔧 ***
const float DIODE_VOLTAGE_DROP = 0.55f; // Caduta misurata empiricamente
float target_voltage = voltage; // Tensione finale desiderata

voltage = voltage + DIODE_VOLTAGE_DROP; // DC/DC deve erogare di più
```

### **Esempio Pratico:**
```
Richiesta: 14.5V target nautico
↓
Compensazione: 14.5V + 0.55V = 15.05V
↓  
DC/DC impostato: 15.05V
↓
Dopo diodo FSV20100V: 15.05V - 0.55V = 14.5V ✅
```

## 📊 **BENEFICI**

1. **Precisione**: Tensione finale corretta al target
2. **Automatico**: Nessun intervento manuale richiesto
3. **Universale**: Funziona per tutte le tensioni (8V-24V)
4. **Empirico**: Basato su misura reale (559mV @ 15V)

## 🎯 **IMPATTO SUL PROBLEMA 13.5V**

Ora il **target nautico 14.35V** diventerà:
- **DC/DC**: 14.35V + 0.55V = **14.90V**
- **Output finale**: **14.35V** (dopo diodo)
- **Gap effettivo**: 14.35V - 13.5V = **850mV** (sufficiente per carica)

## ✅ **RISULTATO ATTESO**

Con questa compensazione, il sistema dovrebbe **finalmente caricare oltre 13.5V** perché la tensione target sarà raggiunta correttamente!

## 🔍 **CALIBRAZIONE FINE**

Se necessario, il valore `DIODE_VOLTAGE_DROP = 0.55f` può essere regolato finemente basandosi su misure reali a diverse correnti. 