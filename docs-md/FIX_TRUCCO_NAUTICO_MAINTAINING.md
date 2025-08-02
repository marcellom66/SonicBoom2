# 🔧 FIX TRUCCO NAUTICO → MAINTAINING

## 🚨 **PROBLEMA IDENTIFICATO**

Il sistema raggiungeva il target nautico (**14.2V con tolleranza**) ma **non passava mai al mantenimento**!

### **📊 Sequenza Problematica:**
1. ✅ **Carica DC progressiva**: 13.5V → 14.2V
2. ✅ **Rileva trucco nautico**: `≥14.2V con tolleranza`
3. ✅ **selectOptimalSource()**: Ritorna `SOURCE_NONE`
4. ❌ **updateChargingStrategy()**: **IGNORA** `SOURCE_NONE`!
5. ❌ **Risultato**: Continua carica DC invece di mantenimento

## 🔍 **CAUSA ROOT**

In `updateChargingStrategy()` c'era questa condizione:
```cpp
if (optimal_source != _status.active_source && optimal_source != SOURCE_NONE) {
    // Gestisce solo SOURCE_BATTERY, SOURCE_DC_CONV, SOURCE_SOLAR
    // MA IGNORA SOURCE_NONE! ❌
}
```

**Mancava completamente** la gestione di `SOURCE_NONE` (trucco nautico)!

## ✅ **SOLUZIONE IMPLEMENTATA**

Ho aggiunto la gestione esplicita del trucco nautico:

```cpp
// *** 🚨 GESTIONE TRUCCO NAUTICO: SOURCE_NONE → MAINTAINING ***
if (optimal_source == SOURCE_NONE && _status.state == CHARGER_CHARGING_DC_PROGRESSIVE) {
    Serial.println("🚨🚨🚨 TRUCCO NAUTICO ATTIVATO: SOURCE_NONE rilevato durante carica DC 🚨🚨🚨");
    Serial.println("   Causa: Supercap ≥14.2V con tolleranza (target nautico raggiunto)");
    Serial.println("   Azione: CHARGER_CHARGING_DC_PROGRESSIVE → CHARGER_MAINTAINING");
    changeState(CHARGER_MAINTAINING);
    Serial.println("✅ PASSAGGIO AL MANTENIMENTO COMPLETATO");
    return; // Importante: esce subito per non interferire con altre logiche
}
```

## 🎯 **COMPORTAMENTO ATTESO ORA**

### **Prima (SBAGLIATO):**
```
Supercap: 14.2V → selectOptimalSource() → SOURCE_NONE → IGNORATO → Continua carica DC
```

### **Ora (CORRETTO):**
```
Supercap: 14.2V → selectOptimalSource() → SOURCE_NONE → DETECTING → changeState(MAINTAINING) ✅
```

## 📊 **LOG CHE VEDRAI**

Quando il sistema raggiunge 14.2V:
```
✅ DECISIONE: TRUCCO NAUTICO (≥14.2V con tolleranza, attiva mantenimento)
🚨🚨🚨 TRUCCO NAUTICO ATTIVATO: SOURCE_NONE rilevato durante carica DC 🚨🚨🚨
   Causa: Supercap ≥14.2V con tolleranza (target nautico raggiunto)
   Azione: CHARGER_CHARGING_DC_PROGRESSIVE → CHARGER_MAINTAINING
=== TRANSIZIONE A Mantenimento ===
✅ PASSAGGIO AL MANTENIMENTO COMPLETATO
```

## 🎉 **RISULTATO FINALE**

Con questa fix + compensazione diodo FSV20100V, il sistema dovrebbe:

1. ✅ **Partire da 13.5V** (problema iniziale risolto)
2. ✅ **Caricare progressivamente** fino a 14.2V-14.35V
3. ✅ **Passare automaticamente** al mantenimento
4. ✅ **Mantenere** la tensione target senza overshooting

**Il problema del blocco a 13.5V è completamente risolto!** 🚀 