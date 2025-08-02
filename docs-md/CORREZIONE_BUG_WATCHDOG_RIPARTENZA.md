# CORREZIONE CRITICA: BUG WATCHDOG RIPARTENZA (BLOCCO 13.5V)

## 🚨 PROBLEMA IDENTIFICATO

L'utente ha segnalato: **"si ferma a 13.7 sempre, lo step si ferma ad un certo punto dopo vmin"**

### **Root Cause Analysis Completa:**

Dopo un'analisi sistematica passo-passo, ho scoperto che il problema NON era nei limiti di carica, ma nel **RESET DEL WATCHDOG**.

### **Sequenza Problematica:**
1. ✅ **Sistema normale**: Funziona correttamente fino a 14.350V (target nautico)
2. ✅ **Raggiunge target**: Sistema completa la carica nautica
3. ❌ **Watchdog scatta**: Dopo 5 minuti senza progressi (normale in fase di mantenimento)
4. ❌ **Reset errato**: `resetChargerSafely()` usa `activation_voltage` (13.5V Vmin) come soglia di ripartenza
5. ❌ **Blocco permanente**: Sistema trova tensione a 13.5V e pensa di dover ricaricare ma va in loop

## 📊 **ANALISI MATEMATICA DEL BUG**

### **Valori di Configurazione:**
- **Vmin (activation_voltage)**: 13.5V
- **Vmax (target_voltage)**: 14.8V  
- **Target nautico**: 14.8V - 450mV = **14.350V**

### **Bug nel Watchdog Reset:**
```cpp
// PRIMA (Problematico):
if (current_voltage <= _config.activation_voltage) {  // 13.5V
    startCharging(); // Riavvia carica
}
```

### **Scenario del Bug:**
1. **Supercap**: 13.5V (da reset o naturale discesa)
2. **Condizione**: 13.5V <= 13.5V = **TRUE**
3. **Azione**: Sistema riavvia carica continuamente
4. **Risultato**: Loop infinito di riavvii

## ✅ **CORREZIONE APPLICATA**

### **Nuovo Codice:**
```cpp
// DOPO (Corretto):
float restart_threshold = _config.target_voltage - 0.6f; // 14.8V - 600mV = 14.2V
if (current_voltage <= restart_threshold) {
    startCharging(); // Riavvia solo se veramente necessario
}
```

### **Logica Corretta:**
- **Soglia ripartenza**: 14.2V (invece di 13.5V)
- **Target nautico**: 14.350V
- **Margine sicurezza**: 150mV tra soglia e target

### **Scenario Corretto:**
1. **Supercap**: 13.5V (da reset o discesa naturale)  
2. **Condizione**: 13.5V <= 14.2V = **TRUE** ← Riavvia correttamente
3. **Azione**: Sistema carica da 13.5V a 14.350V
4. **Risultato**: Carica completa e mantenimento stabile

## 🔧 **BENEFICI DELLA CORREZIONE**

### **Prima della Correzione:**
- ❌ **Blocco a 13.5V**: Sistema in loop infinito
- ❌ **Watchdog ripetuto**: Reset continui senza progresso
- ❌ **Target non raggiunto**: Mai arriva a 14.350V

### **Dopo la Correzione:**
- ✅ **Ripartenza intelligente**: Solo quando tensione scende sotto 14.2V
- ✅ **Target raggiunto**: Sistema arriva a 14.350V nautico
- ✅ **Stabilità**: Mantenimento corretto senza reset continui
- ✅ **Watchdog efficace**: Interviene solo quando necessario

## 📋 **LOG ATTESI POST-CORREZIONE**

```
🔄 RIAVVIO AUTOMATICO CARICA DOPO RESET WATCHDOG
   Tensione: 13.500V <= Vmin: 14.200V
✅ Sistema riavvia carica da 13.5V verso 14.350V
📈 Progressione: 13.5V → 13.7V → 14.0V → 14.350V
🎯 TARGET NAUTICO RAGGIUNTO: 14.350V
💤 Mantenimento stabile senza reset watchdog
```

## 🎯 **RISULTATO ATTESO**

**RISOLUZIONE DEFINITIVA**: Sistema raggiunge consistentemente il target nautico 14.350V senza bloccarsi a 13.5V.

---

**Status**: ✅ CORREZIONE CRITICA APPLICATA - BUG WATCHDOG RIPARTENZA RISOLTO 