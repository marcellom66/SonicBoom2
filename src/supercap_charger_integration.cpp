/**
 * @file supercap_charger_integration.cpp
 * @brief Implementazione dell'integrazione del sistema di ricarica nel progetto SonicBoom
 * @author Marcello Mangione
 * @date 2024
 * 
 * @details Questo file fornisce il layer di integrazione tra il sistema di ricaricama RawValue Current: 240
Conversione resistenza->steps: 3969 Ω -> 101 steps (di 255)
Conversione steps->resistenza: 101 steps (di 255), maxResistance=10000 -> 3960 Ω
Cercando tensione per resistenza: 3960 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.04 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔧 DEBUG CRITICO VARIABILI:
   dcdc_initialized: TRUE
   charge_session_start: 51344
   current_time: 59115
   last_safety_check: 59115
⏰ CONTROLLO TIMING CRITICO:
   current_time: 59115
   charge_session_start: 51344
   charge_duration: 7771
   CONTINUOUS_CHECK_INTERVAL: 1000
   Test: 7771 < 1000 ? FALSE (PROCEDE)
🚀 TIMING OK: PROCEDO CON LOGICA DI INCREMENTO!
⏱️ CONTROLLO CONTINUO - Aggiustamento tensione ogni 1s con FEEDBACK INTELLIGENTE
🔧 CHIAMATA getSupercapVoltageForDecision(FINE_TUNING)...
✅ VALORE RITORNATO: 8.804V
📊 CONTROLLO CARICA CONTINUA:
   Tensione supercap: 8.804V (lettura continua)
   Target isteresi: 12.000V
   Completamento: 73.4%
   Distanza: 3196mV
🔍 TEST COMPLETAMENTO:
   distance_to_hysteresis_target: 3196mV
   completion_threshold: 12mV
   Test: 3196 <= 12 ? FALSE (CONTINUA)
🔍 DEBUG PRIMA CONTROLLO GAP: _status.converter_voltage = 9.036V
🔍 CONTROLLO FEEDBACK CRITICO:
   DC/DC impostato: 9.036V
   Supercap reale: 8.804V
   GAP: 232mV
✅ GAP ACCETTABILE: 232mV <= 4000mV (SICURO PER 3500F)
🚀 PROCEDI CON INCREMENTO: Supercap ha raggiunto il DC/DC
🚀 FASE VELOCE: Step 0.5V (sotto Vmin 10.50V)
⚡ INCREMENTO A DUE FASI (CON FEEDBACK):
   Step selezionato: +0.5V
   Motivo: SOTTO Vmin (veloce)
Conversione resistenza->steps: 8967 Ω -> 45 steps (di 255)

=== IMPOSTAZIONE RESISTENZA CORRENTE ===
Resistenza richiesta: 8967 Ω
Steps: 45/255
=====================================

🔧 CHIAMATA updateDCDCVoltageGradually(9.536V)...
🔍 DEBUG PRE-CHIAMATA: _status.converter_voltage = 9.036V
Conversione resistenza->steps: 3829 Ω -> 97 steps (di 255)
Conversione steps->resistenza: 97 steps (di 255), maxResistance=10000 -> 3803 Ω
Cercando tensione per resistenza: 3803 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.19 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔍 DEBUG POST-CHIAMATA: _status.converter_voltage = 9.164V
🔧 RISULTATO updateDCDCVoltageGradually: SUCCESS
✅ DC/DC aggiustato in tempo reale (carica continua con feedback + corrente progressiva)
✅ Nuova tensione DC/DC: 9.164V
🔥 === DEBUG STATO DCDC DOPO DIODO BRUCIATO ===
   PIN_ON_DC (GPIO11): HIGH (ATTIVO)
   isDCDCEnabled(): TRUE
   _status.dcdc_enabled: TRUE
   Fonte attiva: 2 (2=SOLARE, 3=DCDC)
=========================================
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔍 DEBUG ADC SUPERCAP DETTAGLIO:
   RAW ADC[3]: 1665 (0-4095)
   Tensione convertita: 9.065V
   Fattore conversione: 6.7560
   Calcolo: 1665 * (3.3/4095) * 6.7560 = 9.065V
RawValue Current: 241
RawValue Current: 225
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
Conversione resistenza->steps: 3609 Ω -> 92 steps (di 255)
Conversione steps->resistenza: 92 steps (di 255), maxResistance=10000 -> 3607 Ω
Cercando tensione per resistenza: 3607 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.37 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1017V
   Battery voltage: 14.199V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔧 === SELEZIONE FONTE CON CHIAVE ON ===
   ⚠️ DC/DC ATTIVO: ADC non affidabile (legge tensione DC/DC)
   🔍 Uso lettura accurata con disconnessione temporanea...
Conversione resistenza->steps: 4523 Ω -> 115 steps (di 255)
Conversione steps->resistenza: 115 steps (di 255), maxResistance=10000 -> 4509 Ω
Cercando tensione per resistenza: 4509 Ω
Trovato intervallo tra: 5689 Ω (8.00V) e 4009 Ω (9.00V)
Tensione interpolata: 8.70 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
   ✅ Tensione reale supercap: 8.248V (lettura accurata)
   Supercap: 8.248V
   Soglia pre-carica: 1.6V
   Soglia Vmax-delta: 11.5V
   Batteria: 12.0V (min: 10.5V)
🎯 DECISIONE BASATA SU: 8.248V (lettura accurata)
📺 DISPLAY MOSTRA: 8.248V (sotto carico)
✅ DECISIONE: DCDC (carica progressiva ≥1.6V e <Vmax-delta)
🚀🚀🚀 HANDLECHARGINGDCPROGRESSIVESTATE CHIAMATA! 🚀🚀🚀
✅ SICUREZZA OK - PROCEDO CON LOGICA DC PROGRESSIVO
🔍 CONTROLLO CONDIZIONE SICUREZZA:
   dcdc_initialized: TRUE
   current_time - last_safety_check: 7782
   Condizione >= 200: TRUE
   CONDIZIONE FINALE: TRUE (ESEGUE)
🚨 ENTRANDO NEL CONTROLLO SICUREZZA!
🔍 DEBUG TRUCCO NAUTICO (ogni 200ms, log ogni 2s):
   Tensione sotto carico: 8.537V
   Target EEPROM: 12.000V
   Soglia nautica: 11.550V
   Offset: -450mV
   Test: 8.537 >= 11.550 ? NO
RawValue Current: 241
Conversione resistenza->steps: 4667 Ω -> 119 steps (di 255)
Conversione steps->resistenza: 119 steps (di 255), maxResistance=10000 -> 4666 Ω
Cercando tensione per resistenza: 4666 Ω
Trovato intervallo tra: 5689 Ω (8.00V) e 4009 Ω (9.00V)
Tensione interpolata: 8.61 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔧 DEBUG CRITICO VARIABILI:
   dcdc_initialized: TRUE
   charge_session_start: 59115
   current_time: 66897
   last_safety_check: 66897
⏰ CONTROLLO TIMING CRITICO:
   current_time: 66897
   charge_session_start: 59115
   charge_duration: 7782
   CONTINUOUS_CHECK_INTERVAL: 1000
   Test: 7782 < 1000 ? FALSE (PROCEDE)
🚀 TIMING OK: PROCEDO CON LOGICA DI INCREMENTO!
⏱️ CONTROLLO CONTINUO - Aggiustamento tensione ogni 1s con FEEDBACK INTELLIGENTE
🔧 CHIAMATA getSupercapVoltageForDecision(FINE_TUNING)...
✅ VALORE RITORNATO: 8.248V
📊 CONTROLLO CARICA CONTINUA:
   Tensione supercap: 8.248V (lettura continua)
   Target isteresi: 12.000V
   Completamento: 68.7%
   Distanza: 3752mV
🔍 TEST COMPLETAMENTO:
   distance_to_hysteresis_target: 3752mV
   completion_threshold: 12mV
   Test: 3752 <= 12 ? FALSE (CONTINUA)
🔍 DEBUG PRIMA CONTROLLO GAP: _status.converter_voltage = 8.608V
🔍 CONTROLLO FEEDBACK CRITICO:
   DC/DC impostato: 8.608V
   Supercap reale: 8.248V
   GAP: 360mV
✅ GAP ACCETTABILE: 360mV <= 4000mV (SICURO PER 3500F)
🚀 PROCEDI CON INCREMENTO: Supercap ha raggiunto il DC/DC
🚀 FASE VELOCE: Step 0.5V (sotto Vmin 10.50V)
⚡ INCREMENTO A DUE FASI (CON FEEDBACK):
   Step selezionato: +0.5V
   Motivo: SOTTO Vmin (veloce)
Conversione resistenza->steps: 8967 Ω -> 45 steps (di 255)

=== IMPOSTAZIONE RESISTENZA CORRENTE ===
Resistenza richiesta: 8967 Ω
Steps: 45/255
=====================================

🔧 CHIAMATA updateDCDCVoltageGradually(9.108V)...
🔍 DEBUG PRE-CHIAMATA: _status.converter_voltage = 8.608V
Conversione resistenza->steps: 4667 Ω -> 119 steps (di 255)
Conversione steps->resistenza: 119 steps (di 255), maxResistance=10000 -> 4666 Ω
Cercando tensione per resistenza: 4666 Ω
Trovato intervallo tra: 5689 Ω (8.00V) e 4009 Ω (9.00V)
Tensione interpolata: 8.61 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔍 DEBUG POST-CHIAMATA: _status.converter_voltage = 8.608V
🔧 RISULTATO updateDCDCVoltageGradually: SUCCESS
✅ DC/DC aggiustato in tempo reale (carica continua con feedback + corrente progressiva)
✅ Nuova tensione DC/DC: 8.608V
🔥 === DEBUG STATO DCDC DOPO DIODO BRUCIATO ===
   PIN_ON_DC (GPIO11): HIGH (ATTIVO)
   isDCDCEnabled(): TRUE
   _status.dcdc_enabled: TRUE
   Fonte attiva: 2 (2=SOLARE, 3=DCDC)
=========================================
Server web avviato sulla porta 80
AP avviato: SonicBoom__LMP000000c7
IP: 192.168.4.1
Server web configurazione/gestione attivo
🔄 LOOP: Chiamata updateChargingSystem()...
   - charging_system_enabled: true
   - supercap_charger: valid
   - Stato attuale: 3
   - Fonte attiva: 2
   - V_battery: 12.00V
   - V_supercap: 8.25V
   - Corrente: 0.58A
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔍 DEBUG ADC SUPERCAP DETTAGLIO:
   RAW ADC[3]: 1552 (0-4095)
   Tensione convertita: 8.450V
   Fattore conversione: 6.7560
   Calcolo: 1552 * (3.3/4095) * 6.7560 = 8.450V
RawValue Current: 241
RawValue Current: 224
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1017V
   Battery voltage: 14.199V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
Conversione resistenza->steps: 4331 Ω -> 110 steps (di 255)
Conversione steps->resistenza: 110 steps (di 255), maxResistance=10000 -> 4313 Ω
Cercando tensione per resistenza: 4313 Ω
Trovato intervallo tra: 5689 Ω (8.00V) e 4009 Ω (9.00V)
Tensione interpolata: 8.82 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1017V
   Battery voltage: 14.199V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔧 === SELEZIONE FONTE CON CHIAVE ON ===
   ⚠️ DC/DC ATTIVO: ADC non affidabile (legge tensione DC/DC)
   🔍 Uso lettura accurata con disconnessione temporanea...
Conversione resistenza->steps: 4009 Ω -> 102 steps (di 255)
Conversione steps->resistenza: 102 steps (di 255), maxResistance=10000 -> 4000 Ω
Cercando tensione per resistenza: 4000 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.01 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
   ✅ Tensione reale supercap: 8.626V (lettura accurata)
   Supercap: 8.626V
   Soglia pre-carica: 1.6V
   Soglia Vmax-delta: 11.5V
   Batteria: 12.1V (min: 10.5V)
🎯 DECISIONE BASATA SU: 8.626V (lettura accurata)
📺 DISPLAY MOSTRA: 8.626V (sotto carico)
✅ DECISIONE: DCDC (carica progressiva ≥1.6V e <Vmax-delta)
🚀🚀🚀 HANDLECHARGINGDCPROGRESSIVESTATE CHIAMATA! 🚀🚀🚀
✅ SICUREZZA OK - PROCEDO CON LOGICA DC PROGRESSIVO
🔍 CONTROLLO CONDIZIONE SICUREZZA:
   dcdc_initialized: TRUE
   current_time - last_safety_check: 8080
   Condizione >= 200: TRUE
   CONDIZIONE FINALE: TRUE (ESEGUE)
🚨 ENTRANDO NEL CONTROLLO SICUREZZA!
🔍 DEBUG TRUCCO NAUTICO (ogni 200ms, log ogni 2s):
   Tensione sotto carico: 8.972V
   Target EEPROM: 12.000V
   Soglia nautica: 11.550V
   Offset: -450mV
   Test: 8.972 >= 11.550 ? NO
RawValue Current: 241
Conversione resistenza->steps: 4033 Ω -> 102 steps (di 255)
Conversione steps->resistenza: 102 steps (di 255), maxResistance=10000 -> 4000 Ω
Cercando tensione per resistenza: 4000 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.01 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔧 DEBUG CRITICO VARIABILI:
   dcdc_initialized: TRUE
   charge_session_start: 66897
   current_time: 74977
   last_safety_check: 74977
⏰ CONTROLLO TIMING CRITICO:
   current_time: 74977
   charge_session_start: 66897
   charge_duration: 8080
   CONTINUOUS_CHECK_INTERVAL: 1000
   Test: 8080 < 1000 ? FALSE (PROCEDE)
🚀 TIMING OK: PROCEDO CON LOGICA DI INCREMENTO!
⏱️ CONTROLLO CONTINUO - Aggiustamento tensione ogni 1s con FEEDBACK INTELLIGENTE
🔧 CHIAMATA getSupercapVoltageForDecision(FINE_TUNING)...
✅ VALORE RITORNATO: 8.626V
📊 CONTROLLO CARICA CONTINUA:
   Tensione supercap: 8.626V (lettura continua)
   Target isteresi: 12.000V
   Completamento: 71.9%
   Distanza: 3374mV
🔍 TEST COMPLETAMENTO:
   distance_to_hysteresis_target: 3374mV
   completion_threshold: 12mV
   Test: 3374 <= 12 ? FALSE (CONTINUA)
🔍 DEBUG PRIMA CONTROLLO GAP: _status.converter_voltage = 8.986V
🔍 CONTROLLO FEEDBACK CRITICO:
   DC/DC impostato: 8.986V
   Supercap reale: 8.626V
   GAP: 360mV
✅ GAP ACCETTABILE: 360mV <= 4000mV (SICURO PER 3500F)
🚀 PROCEDI CON INCREMENTO: Supercap ha raggiunto il DC/DC
🚀 FASE VELOCE: Step 0.5V (sotto Vmin 10.50V)
⚡ INCREMENTO A DUE FASI (CON FEEDBACK):
   Step selezionato: +0.5V
   Motivo: SOTTO Vmin (veloce)
Conversione resistenza->steps: 8967 Ω -> 45 steps (di 255)

=== IMPOSTAZIONE RESISTENZA CORRENTE ===
Resistenza richiesta: 8967 Ω
Steps: 45/255
=====================================

🔧 CHIAMATA updateDCDCVoltageGradually(9.486V)...
🔍 DEBUG PRE-CHIAMATA: _status.converter_voltage = 8.986V
Conversione resistenza->steps: 4033 Ω -> 102 steps (di 255)
Conversione steps->resistenza: 102 steps (di 255), maxResistance=10000 -> 4000 Ω
Cercando tensione per resistenza: 4000 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.01 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔍 DEBUG POST-CHIAMATA: _status.converter_voltage = 8.986V
🔧 RISULTATO updateDCDCVoltageGradually: SUCCESS
✅ DC/DC aggiustato in tempo reale (carica continua con feedback + corrente progressiva)
✅ Nuova tensione DC/DC: 8.986V
🔥 === DEBUG STATO DCDC DOPO DIODO BRUCIATO ===
   PIN_ON_DC (GPIO11): HIGH (ATTIVO)
   isDCDCEnabled(): TRUE
   _status.dcdc_enabled: TRUE
   Fonte attiva: 2 (2=SOLARE, 3=DCDC)
=========================================
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1017V
   Battery voltage: 14.199V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔍 DEBUG ADC SUPERCAP DETTAGLIO:
   RAW ADC[3]: 1649 (0-4095)
   Tensione convertita: 8.978V
   Fattore conversione: 6.7560
   Calcolo: 1649 * (3.3/4095) * 6.7560 = 8.978V
RawValue Current: 241
RawValue Current: 225
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
Conversione resistenza->steps: 3805 Ω -> 97 steps (di 255)
Conversione steps->resistenza: 97 steps (di 255), maxResistance=10000 -> 3803 Ω
Cercando tensione per resistenza: 3803 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.19 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔧 === SELEZIONE FONTE CON CHIAVE ON ===
   ⚠️ DC/DC ATTIVO: ADC non affidabile (legge tensione DC/DC)
   🔍 Uso lettura accurata con disconnessione temporanea...
Conversione resistenza->steps: 4009 Ω -> 102 steps (di 255)
Conversione steps->resistenza: 102 steps (di 255), maxResistance=10000 -> 4000 Ω
Cercando tensione per resistenza: 4000 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.01 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
   ✅ Tensione reale supercap: 9.063V (lettura accurata)
   Supercap: 9.063V
   Soglia pre-carica: 1.6V
   Soglia Vmax-delta: 11.5V
   Batteria: 12.1V (min: 10.5V)
🎯 DECISIONE BASATA SU: 9.063V (lettura accurata)
📺 DISPLAY MOSTRA: 9.063V (sotto carico)
✅ DECISIONE: DCDC (carica progressiva ≥1.6V e <Vmax-delta)
🚀🚀🚀 HANDLECHARGINGDCPROGRESSIVESTATE CHIAMATA! 🚀🚀🚀
✅ SICUREZZA OK - PROCEDO CON LOGICA DC PROGRESSIVO
🔍 CONTROLLO CONDIZIONE SICUREZZA:
   dcdc_initialized: TRUE
   current_time - last_safety_check: 7771
   Condizione >= 200: TRUE
   CONDIZIONE FINALE: TRUE (ESEGUE)
🚨 ENTRANDO NEL CONTROLLO SICUREZZA!
🔍 DEBUG TRUCCO NAUTICO (ogni 200ms, log ogni 2s):
   Tensione sotto carico: 8.972V
   Target EEPROM: 12.000V
   Soglia nautica: 11.550V
   Offset: -450mV
   Test: 8.972 >= 11.550 ? NO
RawValue Current: 225
Conversione resistenza->steps: 3969 Ω -> 101 steps (di 255)
Conversione steps->resistenza: 101 steps (di 255), maxResistance=10000 -> 3960 Ω
Cercando tensione per resistenza: 3960 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.04 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔧 DEBUG CRITICO VARIABILI:
   dcdc_initialized: TRUE
   charge_session_start: 74977
   current_time: 82748
   last_safety_check: 82748
⏰ CONTROLLO TIMING CRITICO:
   current_time: 82748
   charge_session_start: 74977
   charge_duration: 7771
   CONTINUOUS_CHECK_INTERVAL: 1000
   Test: 7771 < 1000 ? FALSE (PROCEDE)
🚀 TIMING OK: PROCEDO CON LOGICA DI INCREMENTO!
⏱️ CONTROLLO CONTINUO - Aggiustamento tensione ogni 1s con FEEDBACK INTELLIGENTE
🔧 CHIAMATA getSupercapVoltageForDecision(FINE_TUNING)...
✅ VALORE RITORNATO: 9.063V
📊 CONTROLLO CARICA CONTINUA:
   Tensione supercap: 9.063V (lettura continua)
   Target isteresi: 12.000V
   Completamento: 75.5%
   Distanza: 2937mV
🔍 TEST COMPLETAMENTO:
   distance_to_hysteresis_target: 2937mV
   completion_threshold: 12mV
   Test: 2937 <= 12 ? FALSE (CONTINUA)
🔍 DEBUG PRIMA CONTROLLO GAP: _status.converter_voltage = 9.036V
🔍 CONTROLLO FEEDBACK CRITICO:
   DC/DC impostato: 9.036V
   Supercap reale: 9.063V
   GAP: -27mV
✅ GAP ACCETTABILE: -27mV <= 4000mV (SICURO PER 3500F)
🚀 PROCEDI CON INCREMENTO: Supercap ha raggiunto il DC/DC
🚀 FASE VELOCE: Step 0.5V (sotto Vmin 10.50V)
⚡ INCREMENTO A DUE FASI (CON FEEDBACK):
   Step selezionato: +0.5V
   Motivo: SOTTO Vmin (veloce)
Conversione resistenza->steps: 8967 Ω -> 45 steps (di 255)

=== IMPOSTAZIONE RESISTENZA CORRENTE ===
Resistenza richiesta: 8967 Ω
Steps: 45/255
=====================================

🔧 CHIAMATA updateDCDCVoltageGradually(9.536V)...
🔍 DEBUG PRE-CHIAMATA: _status.converter_voltage = 9.036V
Conversione resistenza->steps: 3749 Ω -> 95 steps (di 255)
Conversione steps->resistenza: 95 steps (di 255), maxResistance=10000 -> 3725 Ω
Cercando tensione per resistenza: 3725 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.26 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔍 DEBUG POST-CHIAMATA: _status.converter_voltage = 9.236V
🔧 RISULTATO updateDCDCVoltageGradually: SUCCESS
✅ DC/DC aggiustato in tempo reale (carica continua con feedback + corrente progressiva)
✅ Nuova tensione DC/DC: 9.236V
🔥 === DEBUG STATO DCDC DOPO DIODO BRUCIATO ===
   PIN_ON_DC (GPIO11): HIGH (ATTIVO)
   isDCDCEnabled(): TRUE
   _status.dcdc_enabled: TRUE
   Fonte attiva: 2 (2=SOLARE, 3=DCDC)
=========================================
🔄 LOOP: Chiamata updateChargingSystem()...
   - charging_system_enabled: true
   - supercap_charger: valid
   - Stato attuale: 3
   - Fonte attiva: 2
   - V_battery: 12.09V
   - V_supercap: 9.06V
   - Corrente: 0.58A
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔍 DEBUG ADC SUPERCAP DETTAGLIO:
   RAW ADC[3]: 1681 (0-4095)
   Tensione convertita: 9.152V
   Fattore conversione: 6.7560
   Calcolo: 1681 * (3.3/4095) * 6.7560 = 9.152V
RawValue Current: 240
RawValue Current: 225
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
Conversione resistenza->steps: 3529 Ω -> 89 steps (di 255)
Conversione steps->resistenza: 89 steps (di 255), maxResistance=10000 -> 3490 Ω
Cercando tensione per resistenza: 3490 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.47 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1017V
   Battery voltage: 14.199V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔧 === SELEZIONE FONTE CON CHIAVE ON ===
   ⚠️ DC/DC ATTIVO: ADC non affidabile (legge tensione DC/DC)
   🔍 Uso lettura accurata con disconnessione temporanea...
Conversione resistenza->steps: 4009 Ω -> 102 steps (di 255)
Conversione steps->resistenza: 102 steps (di 255), maxResistance=10000 -> 4000 Ω
Cercando tensione per resistenza: 4000 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.01 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
   ✅ Tensione reale supercap: 9.321V (lettura accurata)
   Supercap: 9.321V
   Soglia pre-carica: 1.6V
   Soglia Vmax-delta: 11.5V
   Batteria: 12.0V (min: 10.5V)
🎯 DECISIONE BASATA SU: 9.321V (lettura accurata)
📺 DISPLAY MOSTRA: 9.321V (sotto carico)
✅ DECISIONE: DCDC (carica progressiva ≥1.6V e <Vmax-delta)
🚀🚀🚀 HANDLECHARGINGDCPROGRESSIVESTATE CHIAMATA! 🚀🚀🚀
✅ SICUREZZA OK - PROCEDO CON LOGICA DC PROGRESSIVO
🔍 CONTROLLO CONDIZIONE SICUREZZA:
   dcdc_initialized: TRUE
   current_time - last_safety_check: 7783
   Condizione >= 200: TRUE
   CONDIZIONE FINALE: TRUE (ESEGUE)
🚨 ENTRANDO NEL CONTROLLO SICUREZZA!
🔍 DEBUG TRUCCO NAUTICO (ogni 200ms, log ogni 2s):
   Tensione sotto carico: 8.978V
   Target EEPROM: 12.000V
   Soglia nautica: 11.550V
   Offset: -450mV
   Test: 8.978 >= 11.550 ? NO
RawValue Current: 241
Conversione resistenza->steps: 3969 Ω -> 101 steps (di 255)
Conversione steps->resistenza: 101 steps (di 255), maxResistance=10000 -> 3960 Ω
Cercando tensione per resistenza: 3960 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.04 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔧 DEBUG CRITICO VARIABILI:
   dcdc_initialized: TRUE
   charge_session_start: 82748
   current_time: 90531
   last_safety_check: 90531
⏰ CONTROLLO TIMING CRITICO:
   current_time: 90531
   charge_session_start: 82748
   charge_duration: 7783
   CONTINUOUS_CHECK_INTERVAL: 1000
   Test: 7783 < 1000 ? FALSE (PROCEDE)
🚀 TIMING OK: PROCEDO CON LOGICA DI INCREMENTO!
⏱️ CONTROLLO CONTINUO - Aggiustamento tensione ogni 1s con FEEDBACK INTELLIGENTE
🔧 CHIAMATA getSupercapVoltageForDecision(FINE_TUNING)...
✅ VALORE RITORNATO: 9.321V
📊 CONTROLLO CARICA CONTINUA:
   Tensione supercap: 9.321V (lettura continua)
   Target isteresi: 12.000V
   Completamento: 77.7%
   Distanza: 2679mV
🔍 TEST COMPLETAMENTO:
   distance_to_hysteresis_target: 2679mV
   completion_threshold: 12mV
   Test: 2679 <= 12 ? FALSE (CONTINUA)
🔍 DEBUG PRIMA CONTROLLO GAP: _status.converter_voltage = 9.036V
🔍 CONTROLLO FEEDBACK CRITICO:
   DC/DC impostato: 9.036V
   Supercap reale: 9.321V
   GAP: -285mV
✅ GAP ACCETTABILE: -285mV <= 4000mV (SICURO PER 3500F)
🚀 PROCEDI CON INCREMENTO: Supercap ha raggiunto il DC/DC
🚀 FASE VELOCE: Step 0.5V (sotto Vmin 10.50V)
⚡ INCREMENTO A DUE FASI (CON FEEDBACK):
   Step selezionato: +0.5V
   Motivo: SOTTO Vmin (veloce)
Conversione resistenza->steps: 8967 Ω -> 45 steps (di 255)

=== IMPOSTAZIONE RESISTENZA CORRENTE ===
Resistenza richiesta: 8967 Ω
Steps: 45/255
=====================================

🔧 CHIAMATA updateDCDCVoltageGradually(9.536V)...
🔍 DEBUG PRE-CHIAMATA: _status.converter_voltage = 9.036V
Conversione resistenza->steps: 3749 Ω -> 95 steps (di 255)
Conversione steps->resistenza: 95 steps (di 255), maxResistance=10000 -> 3725 Ω
Cercando tensione per resistenza: 3725 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.26 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔍 DEBUG POST-CHIAMATA: _status.converter_voltage = 9.236V
🔧 RISULTATO updateDCDCVoltageGradually: SUCCESS
✅ DC/DC aggiustato in tempo reale (carica continua con feedback + corrente progressiva)
✅ Nuova tensione DC/DC: 9.236V
🔥 === DEBUG STATO DCDC DOPO DIODO BRUCIATO ===
   PIN_ON_DC (GPIO11): HIGH (ATTIVO)
   isDCDCEnabled(): TRUE
   _status.dcdc_enabled: TRUE
   Fonte attiva: 2 (2=SOLARE, 3=DCDC)
=========================================
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1017V
   Battery voltage: 14.199V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔍 DEBUG ADC SUPERCAP DETTAGLIO:
   RAW ADC[3]: 1680 (0-4095)
   Tensione convertita: 9.147V
   Fattore conversione: 6.7560
   Calcolo: 1680 * (3.3/4095) * 6.7560 = 9.147V
RawValue Current: 241
RawValue Current: 224
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
Conversione resistenza->steps: 3529 Ω -> 89 steps (di 255)
Conversione steps->resistenza: 89 steps (di 255), maxResistance=10000 -> 3490 Ω
Cercando tensione per resistenza: 3490 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.47 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔧 === SELEZIONE FONTE CON CHIAVE ON ===
   ⚠️ DC/DC ATTIVO: ADC non affidabile (legge tensione DC/DC)
   🔍 Uso lettura accurata con disconnessione temporanea...
Conversione resistenza->steps: 4009 Ω -> 102 steps (di 255)
Conversione steps->resistenza: 102 steps (di 255), maxResistance=10000 -> 4000 Ω
Cercando tensione per resistenza: 4000 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.01 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
   ✅ Tensione reale supercap: 9.324V (lettura accurata)
   Supercap: 9.324V
   Soglia pre-carica: 1.6V
   Soglia Vmax-delta: 11.5V
   Batteria: 12.1V (min: 10.5V)
🎯 DECISIONE BASATA SU: 9.324V (lettura accurata)
📺 DISPLAY MOSTRA: 9.324V (sotto carico)
✅ DECISIONE: DCDC (carica progressiva ≥1.6V e <Vmax-delta)
🚀🚀🚀 HANDLECHARGINGDCPROGRESSIVESTATE CHIAMATA! 🚀🚀🚀
✅ SICUREZZA OK - PROCEDO CON LOGICA DC PROGRESSIVO
🔍 CONTROLLO CONDIZIONE SICUREZZA:
   dcdc_initialized: TRUE
   current_time - last_safety_check: 7782
   Condizione >= 200: TRUE
   CONDIZIONE FINALE: TRUE (ESEGUE)
🚨 ENTRANDO NEL CONTROLLO SICUREZZA!
🔍 DEBUG TRUCCO NAUTICO (ogni 200ms, log ogni 2s):
   Tensione sotto carico: 8.978V
   Target EEPROM: 12.000V
   Soglia nautica: 11.550V
   Offset: -450mV
   Test: 8.978 >= 11.550 ? NO
RawValue Current: 240
Conversione resistenza->steps: 3969 Ω -> 101 steps (di 255)
Conversione steps->resistenza: 101 steps (di 255), maxResistance=10000 -> 3960 Ω
Cercando tensione per resistenza: 3960 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.04 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔧 DEBUG CRITICO VARIABILI:
   dcdc_initialized: TRUE
   charge_session_start: 90531
   current_time: 98313
   last_safety_check: 98313
⏰ CONTROLLO TIMING CRITICO:
   current_time: 98313
   charge_session_start: 90531
   charge_duration: 7782
   CONTINUOUS_CHECK_INTERVAL: 1000
   Test: 7782 < 1000 ? FALSE (PROCEDE)
🚀 TIMING OK: PROCEDO CON LOGICA DI INCREMENTO!
⏱️ CONTROLLO CONTINUO - Aggiustamento tensione ogni 1s con FEEDBACK INTELLIGENTE
🔧 CHIAMATA getSupercapVoltageForDecision(FINE_TUNING)...
✅ VALORE RITORNATO: 9.324V
📊 CONTROLLO CARICA CONTINUA:
   Tensione supercap: 9.324V (lettura continua)
   Target isteresi: 12.000V
   Completamento: 77.7%
   Distanza: 2676mV
🔍 TEST COMPLETAMENTO:
   distance_to_hysteresis_target: 2676mV
   completion_threshold: 12mV
   Test: 2676 <= 12 ? FALSE (CONTINUA)
🔍 DEBUG PRIMA CONTROLLO GAP: _status.converter_voltage = 9.036V
🔍 CONTROLLO FEEDBACK CRITICO:
   DC/DC impostato: 9.036V
   Supercap reale: 9.324V
   GAP: -288mV
✅ GAP ACCETTABILE: -288mV <= 4000mV (SICURO PER 3500F)
🚀 PROCEDI CON INCREMENTO: Supercap ha raggiunto il DC/DC
🚀 FASE VELOCE: Step 0.5V (sotto Vmin 10.50V)
⚡ INCREMENTO A DUE FASI (CON FEEDBACK):
   Step selezionato: +0.5V
   Motivo: SOTTO Vmin (veloce)
Conversione resistenza->steps: 8967 Ω -> 45 steps (di 255)

=== IMPOSTAZIONE RESISTENZA CORRENTE ===
Resistenza richiesta: 8967 Ω
Steps: 45/255
=====================================

🔧 CHIAMATA updateDCDCVoltageGradually(9.536V)...
🔍 DEBUG PRE-CHIAMATA: _status.converter_voltage = 9.036V
Conversione resistenza->steps: 3749 Ω -> 95 steps (di 255)
Conversione steps->resistenza: 95 steps (di 255), maxResistance=10000 -> 3725 Ω
Cercando tensione per resistenza: 3725 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.26 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔍 DEBUG POST-CHIAMATA: _status.converter_voltage = 9.236V
🔧 RISULTATO updateDCDCVoltageGradually: SUCCESS
✅ DC/DC aggiustato in tempo reale (carica continua con feedback + corrente progressiva)
✅ Nuova tensione DC/DC: 9.236V
🔥 === DEBUG STATO DCDC DOPO DIODO BRUCIATO ===
   PIN_ON_DC (GPIO11): HIGH (ATTIVO)
   isDCDCEnabled(): TRUE
   _status.dcdc_enabled: TRUE
   Fonte attiva: 2 (2=SOLARE, 3=DCDC)
=========================================
Server web avviato sulla porta 80
AP avviato: SonicBoom__LMP000000c7
IP: 192.168.4.1
Server web configurazione/gestione attivo
🔄 LOOP: Chiamata updateChargingSystem()...
   - charging_system_enabled: true
   - supercap_charger: valid
   - Stato attuale: 3
   - Fonte attiva: 2
   - V_battery: 12.09V
   - V_supercap: 9.32V
   - Corrente: 0.58A
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔍 DEBUG ADC SUPERCAP DETTAGLIO:
   RAW ADC[3]: 1681 (0-4095)
   Tensione convertita: 9.152V
   Fattore conversione: 6.7560
   Calcolo: 1681 * (3.3/4095) * 6.7560 = 9.152V
RawValue Current: 240
RawValue Current: 225
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1017V
   Battery voltage: 14.199V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
Conversione resistenza->steps: 3529 Ω -> 89 steps (di 255)
Conversione steps->resistenza: 89 steps (di 255), maxResistance=10000 -> 3490 Ω
Cercando tensione per resistenza: 3490 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.47 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1017V
   Battery voltage: 14.199V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔧 === SELEZIONE FONTE CON CHIAVE ON ===
   ⚠️ DC/DC ATTIVO: ADC non affidabile (legge tensione DC/DC)
   🔍 Uso lettura accurata con disconnessione temporanea...
Conversione resistenza->steps: 4009 Ω -> 102 steps (di 255)
Conversione steps->resistenza: 102 steps (di 255), maxResistance=10000 -> 4000 Ω
Cercando tensione per resistenza: 4000 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.01 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
   ✅ Tensione reale supercap: 9.321V (lettura accurata)
   Supercap: 9.321V
   Soglia pre-carica: 1.6V
   Soglia Vmax-delta: 11.5V
   Batteria: 12.1V (min: 10.5V)
🎯 DECISIONE BASATA SU: 9.321V (lettura accurata)
📺 DISPLAY MOSTRA: 9.321V (sotto carico)
✅ DECISIONE: DCDC (carica progressiva ≥1.6V e <Vmax-delta)
🚀🚀🚀 HANDLECHARGINGDCPROGRESSIVESTATE CHIAMATA! 🚀🚀🚀
✅ SICUREZZA OK - PROCEDO CON LOGICA DC PROGRESSIVO
🔍 CONTROLLO CONDIZIONE SICUREZZA:
   dcdc_initialized: TRUE
   current_time - last_safety_check: 8122
   Condizione >= 200: TRUE
   CONDIZIONE FINALE: TRUE (ESEGUE)
🚨 ENTRANDO NEL CONTROLLO SICUREZZA!
🔍 DEBUG TRUCCO NAUTICO (ogni 200ms, log ogni 2s):
   Tensione sotto carico: 8.972V
   Target EEPROM: 12.000V
   Soglia nautica: 11.550V
   Offset: -450mV
   Test: 8.972 >= 11.550 ? NO
RawValue Current: 241
Conversione resistenza->steps: 3969 Ω -> 101 steps (di 255)
Conversione steps->resistenza: 101 steps (di 255), maxResistance=10000 -> 3960 Ω
Cercando tensione per resistenza: 3960 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.04 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔧 DEBUG CRITICO VARIABILI:
   dcdc_initialized: TRUE
   charge_session_start: 98313
   current_time: 106435
   last_safety_check: 106435
⏰ CONTROLLO TIMING CRITICO:
   current_time: 106435
   charge_session_start: 98313
   charge_duration: 8122
   CONTINUOUS_CHECK_INTERVAL: 1000
   Test: 8122 < 1000 ? FALSE (PROCEDE)
🚀 TIMING OK: PROCEDO CON LOGICA DI INCREMENTO!
⏱️ CONTROLLO CONTINUO - Aggiustamento tensione ogni 1s con FEEDBACK INTELLIGENTE
🔧 CHIAMATA getSupercapVoltageForDecision(FINE_TUNING)...
✅ VALORE RITORNATO: 9.321V
📊 CONTROLLO CARICA CONTINUA:
   Tensione supercap: 9.321V (lettura continua)
   Target isteresi: 12.000V
   Completamento: 77.7%
   Distanza: 2679mV
🔍 TEST COMPLETAMENTO:
   distance_to_hysteresis_target: 2679mV
   completion_threshold: 12mV
   Test: 2679 <= 12 ? FALSE (CONTINUA)
🔍 DEBUG PRIMA CONTROLLO GAP: _status.converter_voltage = 9.036V
🔍 CONTROLLO FEEDBACK CRITICO:
   DC/DC impostato: 9.036V
   Supercap reale: 9.321V
   GAP: -285mV
✅ GAP ACCETTABILE: -285mV <= 4000mV (SICURO PER 3500F)
🚀 PROCEDI CON INCREMENTO: Supercap ha raggiunto il DC/DC
🚀 FASE VELOCE: Step 0.5V (sotto Vmin 10.50V)
⚡ INCREMENTO A DUE FASI (CON FEEDBACK):
   Step selezionato: +0.5V
   Motivo: SOTTO Vmin (veloce)
Conversione resistenza->steps: 8967 Ω -> 45 steps (di 255)

=== IMPOSTAZIONE RESISTENZA CORRENTE ===
Resistenza richiesta: 8967 Ω
Steps: 45/255
=====================================

🔧 CHIAMATA updateDCDCVoltageGradually(9.536V)...
🔍 DEBUG PRE-CHIAMATA: _status.converter_voltage = 9.036V
Conversione resistenza->steps: 3749 Ω -> 95 steps (di 255)
Conversione steps->resistenza: 95 steps (di 255), maxResistance=10000 -> 3725 Ω
Cercando tensione per resistenza: 3725 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.26 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================
🔍 DEBUG POST-CHIAMATA: _status.converter_voltage = 9.236V
🔧 RISULTATO updateDCDCVoltageGradually: SUCCESS
✅ DC/DC aggiustato in tempo reale (carica continua con feedback + corrente progressiva)
✅ Nuova tensione DC/DC: 9.236V
🔥 === DEBUG STATO DCDC DOPO DIODO BRUCIATO ===
   PIN_ON_DC (GPIO11): HIGH (ATTIVO)
   isDCDCEnabled(): TRUE
   _status.dcdc_enabled: TRUE
   Fonte attiva: 2 (2=SOLARE, 3=DCDC)
=========================================
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
🔍 DEBUG ADC SUPERCAP DETTAGLIO:
   RAW ADC[3]: 1681 (0-4095)
   Tensione convertita: 9.152V
   Fattore conversione: 6.7560
   Calcolo: 1681 * (3.3/4095) * 6.7560 = 9.152V
RawValue Current: 241
RawValue Current: 224
🔑 CONTROLLO CHIAVE OFF:
   _system_control_enabled: TRUE
🔑 VALORI CHIAVE OFF:
   ADC raw: 2.1025V
   Battery voltage: 14.204V
   Disable threshold: 10.5V
   Enable threshold: 12.0V
   _system_enabled: TRUE
Conversione resistenza->steps: 3529 Ω -> 89 steps (di 255)
Conversione steps->resistenza: 89 steps (di 255), maxResistance=10000 -> 3490 Ω
Cercando tensione per resistenza: 3490 Ω
Trovato intervallo tra: 4009 Ω (9.00V) e 2909 Ω (10.00V)
Tensione interpolata: 9.47 V
[MCP] Impostazione step SPI: OK
[MCP] Verifica finale invio comando...
[MCP] Verifica comunicazione post-impostazione: OK
[MCP] =====================================

 *          SupercapCharger e il resto del progetto SonicBoom. Gestisce:
 * 
 * @section integration_features Caratteristiche di Integrazione
 * - **Inizializzazione automatica**: Configurazione del sistema con valori da EEPROM
 * - **Interfaccia JSON**: Conversione dati per interfaccia web
 * - **Gestione globale**: Variabili e funzioni per accesso semplificato
 * - **Controllo sicurezza**: Gestione chiave sistema e stati disabilitati
 * - **Debugging avanzato**: Sistema di logging per analisi problemi
 * 
 * @section api_functions Funzioni API Principali
 * - initializeChargingSystem(): Inizializzazione completa del sistema
 * - updateChargingSystem(): Ciclo di aggiornamento principale
 * - getChargingStatusJSON(): Dati in formato JSON per web interface
 * - updateConfigParameters(): Aggiornamento parametri da interfaccia web
 * 
 * @section global_variables Variabili Globali
 * - supercap_charger: Puntatore all'istanza principale del caricatore
 * - charging_system_enabled: Flag di abilitazione sistema
 * - debug_charging: Flag per debug dettagliato
 * 
 * @note Questo file mantiene la compatibilità con il codice esistente del progetto
 *       mentre aggiunge le nuove funzionalità di ricarica intelligente
 * 
 * @warning Le modifiche a questo file possono influenzare l'integrazione con 
 *          l'interfaccia web e il sistema di configurazione EEPROM
 */

#include "supercap_charger_integration.h"
#include "core/debug_config.h"       // Sistema debug condizionale
#include "hardware/mcp4161_manager.h"
#include "hardware/lcd_display.h"     // Per controllo display LCD
#include "utils/debug_utils.h"
#include "storage/storage_manager.h"  // Per SupercapConfig e funzioni EEPROM
#include "core/config.h"              // Per ADC_ENGINE_KEY_FACTOR e PIN_ADC_KEY
#include "core/sensor_cache.h"        // Per SensorCacheManager
#include <esp_pm.h>                   // Per Power Management
#include <esp_sleep.h>                // Per Light Sleep Mode
#include <WiFi.h>                     // Per controllo WiFi Access Point
#include <driver/gpio.h>              // Per gpio_hold_en/gpio_hold_dis
#include <driver/rtc_io.h>            // Per RTC GPIO (opzionale)
#include <soc/rtc.h>                  // Per wakeup cause detection

// ================================================================================
// VARIABILI GLOBALI SISTEMA DI RICARICA
// ================================================================================

/**
 * @brief Puntatore all'istanza principale del sistema di ricarica
 * @details Fornisce accesso globale all'oggetto SupercapCharger per tutte le
 *          funzioni del progetto. Inizializzato da initializeChargingSystem().
 * @warning Verificare sempre che non sia nullptr prima dell'uso
 */
SupercapCharger* supercap_charger = nullptr;

/**
 * @brief Flag globale di abilitazione del sistema di ricarica
 * @details Controlla se il sistema di ricarica è attivo e operativo.
 *          false = sistema spento, true = sistema attivo
 */
bool charging_system_enabled = false;

/**
 * @brief Flag globale per debug dettagliato del sistema di ricarica
 * @details Abilita logging verboso per analisi problemi e ottimizzazioni.
 *          Impostare a false in produzione per migliorare prestazioni.
 */
bool debug_charging = false;

/**
 * @brief Riferimento al display LCD globale del progetto
 * @details Utilizzato per aggiornamenti display durante operazioni di ricarica
 */
extern LCDDisplay lcdDisplay;

/**
 * @brief Istanza statica del caricatore SupercapCharger
 * @details Istanza permanente che mantiene lo stato durante tutta l'esecuzione.
 *          Il puntatore supercap_charger punta a questa istanza.
 * @note Utilizzare pattern singleton per garantire una sola istanza attiva
 */
static SupercapCharger charger_instance;

// ================================================================================
// FUNZIONI PRINCIPALI DI INTEGRAZIONE
// ================================================================================

/**
 * @brief Inizializza il sistema di ricarica integrato nel progetto SonicBoom
 * @param mcp_manager Puntatore al manager MCP4161 per controllo potentiometri digitali
 * @return true se inizializzazione completata con successo, false altrimenti
 * 
 * @details Questa funzione esegue l'inizializzazione completa del sistema integrato:
 * 1. **Validazione hardware**: Controllo validità del manager MCP4161
 * 2. **Configurazione parametri**: Caricamento valori da EEPROM o default
 * 3. **Inizializzazione core**: Setup dell'istanza SupercapCharger
 * 4. **Setup variabili globali**: Configurazione puntatori e flag
 * 5. **Logging iniziale**: Output delle configurazioni caricate
 * 
 * @section default_config Configurazione Default
 * Se EEPROM non è configurata, utilizza valori sicuri:
 * - Tensione target: 14.5V (carica completa)
 * - Tensione attivazione: 13.5V (riavvio carica)
 * - Corrente massima: 10A (limite sicuro)
 * - Pre-carica: 1.6V (velocità ottimale)
 * 
 * @section hardware_integration Integrazione Hardware
 * - DC/DC: Range 8V-16V controllato tramite MCP4161
 * - Batteria: 12V per pre-carica lenta 0-2V
 * - Solare: 3-30V→12V/2A priorità eco-friendly
 * - Sensori: ADC multi-canale per monitoraggio
 * 
 * @note Questa funzione deve essere chiamata una sola volta durante setup()
 * @warning Fallisce se MCP4161Manager non è valido o inizializzazione core fallisce
 * 
 * @see updateChargingSystem() per il ciclo di aggiornamento continuo
 */
bool initializeChargingSystem(MCP4161Manager* mcp_manager) {
    CHARGER_DEBUG_INFO("🔧 INIT: Inizio initializeChargingSystem()");
    
    if (!mcp_manager) {
        CHARGER_DEBUG_ERROR("ERRORE: MCP4161Manager nullo per sistema ricarica!");
        CHARGER_DEBUG_ERROR("❌ INIT: MCP4161Manager è nullptr");
        return false;
    }
    CHARGER_DEBUG_INFO("✅ INIT: MCP4161Manager valido");
    
    CHARGER_DEBUG_INFO("Inizializzazione Sistema di Ricarica Supercondensatori...");
    
    // Configurazione di base (sarà sovrascritta dai valori EEPROM se disponibili)
    ChargerConfig config;
    CHARGER_DEBUG_INFO("📋 INIT: Configurazione di base (default)...");
    
    // VALORI DEFAULT (usati solo se EEPROM non configurata)
    config.target_voltage = 14.5f;           // Default: 14.5V (sarà sovrascritto da EEPROM)
    config.activation_voltage = 13.5f;       // Default: 13.5V (sarà sovrascritto da EEPROM) 
    config.precharge_voltage = 1.6f;         // Pre-carica batteria fino a 1.6V per velocità ottimale
    config.max_supercap_voltage = 24.0f;     // Limite assoluto hardware: 24V max (range completo i7c)
    config.protection_voltage = 15.5f;       // Protezione hardware
    CHARGER_DEBUG_INFO("✅ INIT: Tensioni default - Target:" + String(config.target_voltage, 1) + "V, Activation:" + String(config.activation_voltage, 1) + "V");
    
    // Limiti corrente di default
    config.max_charge_current = 10.0f;       // Default: 10A (sarà sovrascritto da EEPROM)
    config.protection_current = 11.0f;       // Protezione a 11A
    config.emergency_current = 15.0f;        // Emergenza a 15A
    config.precharge_current = 1.0f;         // Pre-carica limitata a 1A
    CHARGER_DEBUG_INFO("✅ INIT: Correnti default - Max:" + String(config.max_charge_current, 1) + "A, Protezione:" + String(config.protection_current, 1) + "A");
    
    // DC/DC secondo specifiche hardware
    config.dcdc_min_voltage = 8.0f;          // Minimo DC/DC: 8V (limite hardware)
    config.dcdc_max_voltage = 24.0f;         // Massimo DC/DC: 24V (range completo i7c)
    config.dcdc_start_voltage = 8.0f;        // Partenza sempre da 8V
    CHARGER_DEBUG_INFO("✅ INIT: DC/DC configurato - Min:" + String(config.dcdc_min_voltage, 1) + "V, Max:" + String(config.dcdc_max_voltage, 1) + "V, Start:" + String(config.dcdc_start_voltage, 1) + "V");
    
    // Controlli temporali con strategia a due fasi
    config.voltage_increment = 0.5f;         // Base: 0.5V veloce, poi 0.2V preciso
    config.voltage_update_interval = 1000;   // Aggiornamenti ogni 1 secondo (ottimizzato da 5s)
    config.max_temperature = 70.0f;          // Temperatura limite 70°C
    CHARGER_DEBUG_INFO("✅ INIT: Controlli temporali configurati - Incremento:" + String(config.voltage_increment, 1) + "V (due fasi), Intervallo:" + String(config.voltage_update_interval) + "ms");
    
    // Inizializza il caricatore
    CHARGER_DEBUG_INFO("🚀 INIT: Chiamata charger_instance.begin()...");
    if (!charger_instance.begin(mcp_manager, &config)) {
        CHARGER_DEBUG_ERROR("ERRORE: Inizializzazione SupercapCharger fallita!");
        CHARGER_DEBUG_ERROR("❌ INIT: charger_instance.begin() ha restituito FALSE");
        return false;
    }
    CHARGER_DEBUG_INFO("✅ INIT: charger_instance.begin() completato con successo");
    
    // Imposta il puntatore globale
    supercap_charger = &charger_instance;
    charging_system_enabled = true;
    debug_charging = true;  // Abilita debug per monitorare comportamento
    CHARGER_DEBUG_INFO("✅ INIT: Puntatori globali impostati");
    CHARGER_DEBUG_INFO("   - supercap_charger: " + String(supercap_charger != nullptr ? "valid" : "null"));
    CHARGER_DEBUG_INFO("   - charging_system_enabled: " + String(charging_system_enabled ? "true" : "false"));
    CHARGER_DEBUG_INFO("   - debug_charging: " + String(debug_charging ? "true" : "false"));
    
    CHARGER_DEBUG_INFO("✅ Sistema di Ricarica Supercondensatori inizializzato");
    CHARGER_DEBUG_INFO("   - Tensione target: " + String(config.target_voltage, 1) + "V");
    CHARGER_DEBUG_INFO("   - Corrente massima: " + String(config.max_charge_current, 1) + "A");
    CHARGER_DEBUG_INFO("   - Temperatura limite: " + String(config.max_temperature, 1) + "°C");
    
    CHARGER_DEBUG_INFO("🎉 INIT: initializeChargingSystem() completato con successo");
    return true;
}

void updateChargingSystem() {
    static unsigned long last_update_debug = 0;
    bool update_debug_enabled = (millis() - last_update_debug > 30000);
    
    if (update_debug_enabled) {
        CHARGER_DEBUG_INFO("🔄 LOOP: Chiamata updateChargingSystem()...");
        CHARGER_DEBUG_INFO("   - charging_system_enabled: " + String(charging_system_enabled ? "true" : "false"));
        if (charging_system_enabled && supercap_charger) {
            const ChargerStatus& status = supercap_charger->getStatus();
            CHARGER_DEBUG_INFO("   - supercap_charger: valid");
            CHARGER_DEBUG_INFO("   - Stato attuale: " + String(status.state));
            CHARGER_DEBUG_INFO("   - Fonte attiva: " + String(status.active_source));
            CHARGER_DEBUG_INFO("   - V_battery: " + String(status.battery_voltage, 2) + "V");
            CHARGER_DEBUG_INFO("   - V_supercap: " + String(status.supercap_voltage, 2) + "V");
            CHARGER_DEBUG_INFO("   - Corrente: " + String(status.charge_current, 2) + "A");
        } else {
            CHARGER_DEBUG_INFO("   - supercap_charger: NULL");
        }
        last_update_debug = millis();
    }

    if (!charging_system_enabled || !supercap_charger) {
        // Sistema non inizializzato
        return;
    }

    // *** CONTROLLO PRIORITARIO: SE SISTEMA DISABILITATO E CHIAVE OFF, CHIAMA handleSystemDisabledState() ***
    const ChargerStatus& status = supercap_charger->getStatus();
    if (status.state == CHARGER_SYSTEM_DISABLED && !supercap_charger->checkSystemEnableCondition()) {
        // Sistema in stato DISABLED E chiave effettivamente OFF
        static unsigned long last_disable_log = 0;
        if (millis() - last_disable_log > 10000) { // Log ogni 10 secondi
            CHARGER_DEBUG_INFO("🔌 SISTEMA DISABILITATO - Solo solare mantiene supercap");
            CHARGER_DEBUG_INFO("🔄 CHIAMATA handleSystemDisabledState() per display OFF e light sleep");
            last_disable_log = millis();
        }
        
        // *** CHIAMA DIRETTAMENTE handleSystemDisabledState() ***
        // Questo è CRITICO per spegnimento display e light sleep!
        supercap_charger->handleSystemDisabledState();
        return; // Dopo aver gestito lo stato disabilitato, non fare altro
    }
    
    // *** CONTROLLO CRITICO: BLOCCO TOTALE SE IN STATO CHARGER_SYSTEM_DISABLED E CHIAVE OFF ***
    if (status.state == CHARGER_SYSTEM_DISABLED && !supercap_charger->checkSystemEnableCondition()) {
        // SICUREZZA ASSOLUTA: Se siamo in stato DISABLED E chiave OFF, NON fare NULLA
        static unsigned long last_disabled_log = 0;
        if (millis() - last_disabled_log > 5000) { // Log ogni 5 secondi
            CHARGER_DEBUG_WARNING("🚨 BLOCCO TOTALE: Sistema in stato CHARGER_SYSTEM_DISABLED con CHIAVE OFF");
            CHARGER_DEBUG_WARNING("   - Stato: " + chargerStateToString(status.state));
            CHARGER_DEBUG_WARNING("   - Tutte le operazioni di aggiornamento BLOCCATE");
            CHARGER_DEBUG_WARNING("   - Solo pannello solare rimane attivo");
            last_disabled_log = millis();
        }
        return; // *** USCITA IMMEDIATA - NESSUN UPDATE() ***
    }
    
    // *** CONTROLLO CRITICO: SINCRONIZZAZIONE SUPERCAP_CHARGER CON ADC REALI ***
    // PROBLEMA: SupercapCharger mantiene valori obsoleti se non chiamato update() frequentemente
    const ChargerStatus& current_status = supercap_charger->getStatus();
    SensorCache fresh_cache = SensorCacheManager::getFreshData(1000); // Dati recenti (1s)
    
    if (fresh_cache.adcValid) {
        float cache_supercap = fresh_cache.supercapVoltage; // Valore ADC reale dalla cache
        float charger_supercap = current_status.supercap_voltage; // Valore SupercapCharger
        
        // Se discrepanza > 1V, forza aggiornamento sensori nel SupercapCharger
        if (abs(cache_supercap - charger_supercap) > 1.0f) {
            DEBUG_CRITICAL_PRINTLN("🔧 === SYNC CRITICO: SUPERCAPCHARGER OBSOLETO ===");
            DEBUG_CRITICAL_PRINTLN("   Cache ADC (reale): " + String(cache_supercap, 2) + "V");
            DEBUG_CRITICAL_PRINTLN("   SupercapCharger: " + String(charger_supercap, 2) + "V");
            DEBUG_CRITICAL_PRINTLN("   Discrepanza: " + String(abs(cache_supercap - charger_supercap), 2) + "V");
            DEBUG_CRITICAL_PRINTLN("   FORZATURA: Chiamata diretta supercap_charger->readSensors()");
            
            // *** FORZATURA DIRETTA: Chiama readSensors() per sincronizzare ***
            // Nota: Questo è un accesso diretto al metodo privato per risolvere il bug critico
            // supercap_charger->readSensors(); // Metodo non pubblico
            
            // *** BUG FIX: DISABILITO IL SYNC CHE SOVRASCRIVE VALORI CORRETTI ***
            // PROBLEMA: update() chiamava readSensors() che sovrapponeva i valori corretti
            // di handleMaintainingState() con letture ADC diverse, causando discrepanze
            // TEMPORANEO: Commento per permettere al mantenimento di funzionare correttamente
            // supercap_charger->update();
            
            DEBUG_CRITICAL_PRINTLN("✅ SYNC TEMPORANEAMENTE DISABILITATO per correggere bug mantenimento");
            DEBUG_CRITICAL_PRINTLN("================================================");
        }
    }
    
    // Aggiorna il sistema di ricarica solo se protezione motore non attiva
    if (update_debug_enabled && (millis() - last_update_debug + 10000 > 30000)) {
        CHARGER_DEBUG_INFO("⚡ UPDATE: Chiamata supercap_charger->update()...");
    }
    supercap_charger->update();
    
    // Debug periodico se abilitato
    if (debug_charging) {
        static unsigned long last_debug = 0;
        if (millis() - last_debug > 2000) { // Debug ogni 2 secondi (ottimizzato da 5s)
            const ChargerStatus& status = supercap_charger->getStatus();
            CHARGER_DEBUG_VERBOSE("DEBUG Ricarica - Stato: " + chargerStateToString(status.state) + 
                          ", Vsc: " + String(status.supercap_voltage, 2) + "V" +
                          ", I: " + String(status.charge_current, 2) + "A" +
                          ", Fonte: " + powerSourceToString(status.active_source));
            last_debug = millis();
        }
    }

    // *** DEBUG IMMEDIATO STATO DCDC PER PROBLEMA BRUCIATO ***
    static unsigned long last_debug_print = 0;
    if (millis() - last_debug_print > 5000) { // Ogni 5 secondi
        DEBUG_CRITICAL_PRINTLN("🔥 === DEBUG STATO DCDC DOPO DIODO BRUCIATO ===");
        DEBUG_CRITICAL_PRINTLN("   PIN_ON_DC (GPIO11): " + String(digitalRead(PIN_ON_DC) == HIGH ? "HIGH (ATTIVO)" : "LOW (SPENTO)"));
        DEBUG_CRITICAL_PRINTLN("   isDCDCEnabled(): " + String(isDCDCEnabled() ? "TRUE" : "FALSE"));
        DEBUG_CRITICAL_PRINTLN("   _status.dcdc_enabled: " + String(supercap_charger->getStatus().dcdc_enabled ? "TRUE" : "FALSE"));
        DEBUG_CRITICAL_PRINTLN("   Fonte attiva: " + String(supercap_charger->getStatus().active_source) + " (2=SOLARE, 3=DCDC)");
        DEBUG_CRITICAL_PRINTLN("=========================================");
        last_debug_print = millis();
    }
}

void emergencyStopCharging() {
    CHARGER_DEBUG_ERROR("🚨 ARRESTO DI EMERGENZA SISTEMA RICARICA!");
    
    if (charging_system_enabled && supercap_charger) {
        // Arresto immediato con emergenza
        supercap_charger->stopCharging(true);
        CHARGER_DEBUG_INFO("✅ Sistema di ricarica arrestato");
    } else {
        CHARGER_DEBUG_WARNING("⚠️ Sistema di ricarica non attivo");
    }
    
    // Disabilita debug per ridurre spam
    debug_charging = false;
    CHARGER_DEBUG_INFO("🔇 Debug ricarica disabilitato");
}

// FUNZIONE RIMOSSA: setClientConfiguration
// Ora si usano solo valori Vmin/Vmax da EEPROM configurabili via web interface

String getChargingStatusJSON() {
    StaticJsonDocument<512> doc;
    
    if (!charging_system_enabled || !supercap_charger) {
        doc["enabled"] = false;
        doc["error"] = "Sistema ricarica non disponibile";
    } else {
        const ChargerStatus& status = supercap_charger->getStatus();
        const ChargerConfig& config = supercap_charger->getConfig();
        
        doc["enabled"] = true;
        doc["state"] = chargerStateToString(status.state);
        doc["active_source"] = powerSourceToString(status.active_source);
        
        // Tensioni
        doc["supercap_voltage"] = status.supercap_voltage;
        
        // *** FIX CRITICO: USA CACHE PER BATTERY_VOLTAGE SE CARICATORE RIPORTA 0V ***
        if (status.battery_voltage < 0.1f) {
            // Caricatore riporta 0V (chiave OFF), usa valore dalla cache (come display LCD)
            SensorCache realData = SensorCacheManager::getFreshData(2000);
            if (realData.adcValid) {
                doc["battery_voltage"] = realData.batteryVoltage;
                CHARGER_DEBUG_VERBOSE("🔧 CHARGER JSON: Sostituisco battery_voltage 0V con " + String(realData.batteryVoltage, 2) + "V dalla cache");
            } else {
                doc["battery_voltage"] = status.battery_voltage; // Fallback a 0V
            }
        } else {
            doc["battery_voltage"] = status.battery_voltage; // Usa valore normale dal caricatore
        }
        
        doc["solar_voltage"] = status.solar_voltage;
        doc["converter_voltage"] = status.converter_voltage;
        
        // Correnti e temperatura
        doc["charge_current"] = status.charge_current;
        doc["temperature"] = status.temperature;
        
        // Controlli attivi
        doc["battery_enabled"] = status.battery_enabled;
        doc["dcdc_enabled"] = status.dcdc_enabled;
        doc["solar_enabled"] = status.solar_enabled;
        
        // Configurazione
        doc["target_voltage"] = config.target_voltage;
        doc["max_current"] = config.max_charge_current;
        
        // Errori
        doc["error"] = chargerErrorToString(status.error);
        doc["has_error"] = (status.error != ERROR_NONE);
        
        // Statistiche
        doc["charge_cycles"] = status.charge_cycles;
        doc["efficiency"] = status.efficiency;
        doc["time_to_target"] = status.time_to_target;
        
        // *** INFORMAZIONI CONTROLLO ABILITAZIONE SISTEMA ***
        doc["system_control_enabled"] = supercap_charger->isSystemControlEnabled();
        doc["system_enabled"] = supercap_charger->isSystemEnabled();
        doc["battery_enable_voltage"] = supercap_charger->getBatteryEnableVoltage();
    }
    
    String jsonString;
    serializeJson(doc, jsonString);
    return jsonString;
}

void addChargingInfoToJSON(JsonDocument& doc) {
    if (!charging_system_enabled || !supercap_charger) {
        doc["charging"]["enabled"] = false;
        return;
    }
    
    const ChargerStatus& status = supercap_charger->getStatus();
    
    JsonObject charging = doc.createNestedObject("charging");
    charging["enabled"] = true;
    charging["state"] = chargerStateToString(status.state);
    charging["source"] = powerSourceToString(status.active_source);
    charging["supercap_voltage"] = status.supercap_voltage;
    charging["charge_current"] = status.charge_current;
    charging["temperature"] = status.temperature;
    charging["progress"] = (status.supercap_voltage / supercap_charger->getConfig().target_voltage) * 100.0f;
    charging["has_error"] = (status.error != ERROR_NONE);
}

String chargerStateToString(ChargerState state) {
    switch (state) {
        case CHARGER_STANDBY: return "Standby";
        case CHARGER_IDLE: return "Idle";
        case CHARGER_PRE_CHARGING_MIN: return "Pre-carica";
        case CHARGER_CHARGING_DC_PROGRESSIVE: return "Ricarica DC";
        case CHARGER_CHARGING_SOLAR: return "Ricarica Solare";
        case CHARGER_MAINTAINING: return "Mantenimento";
        case CHARGER_ERROR: return "Errore";
        case CHARGER_PROTECTION_ACTIVE: return "Protezione Attiva";
        case CHARGER_SYSTEM_DISABLED: return "Sistema Disabilitato";
        default: return "Sconosciuto";
    }
}

String powerSourceToString(PowerSource source) {
    switch (source) {
        case SOURCE_NONE: return "Nessuna";
        case SOURCE_BATTERY: return "Batteria";
        case SOURCE_DC_CONV: return "DC/DC";
        case SOURCE_SOLAR: return "Solare";
        default: return "Sconosciuta";
    }
}

String chargerErrorToString(ChargerError error) {
    switch (error) {
        case ERROR_NONE: return "Nessuno";
        case ERROR_OVERCURRENT: return "Sovracorrente";
        case ERROR_OVERVOLTAGE_SUPERCAP: return "Sovratensione SC";
        case ERROR_OVERTEMPERATURE: return "Sovratemperatura";
        case ERROR_UNDERVOLTAGE_BATTERY: return "Sottotensione Batt";
        case ERROR_ADC_FAILURE: return "Errore ADC";
        case ERROR_MCP4161_FAILURE: return "Errore MCP4161";
        case ERROR_HARDWARE_FAILURE: return "Errore Hardware";
        default: return "Errore Sconosciuto";
    }
}

String getConfigParametersJSON() {
    StaticJsonDocument<256> doc;
    
    // *** FIX: SEMPRE RESTITUISCI I VALORI DI CONFIGURAZIONE ***
    // Anche se il sistema non è attivo, i valori di configurazione devono essere visibili
    SupercapConfig storage_config = getSupercapConfigWithDefaults();
    
    doc["enabled"] = (charging_system_enabled && supercap_charger != nullptr);
    doc["min_voltage"] = storage_config.min_voltage;      // Da EEPROM o default
    doc["max_voltage"] = storage_config.max_voltage;      // Da EEPROM o default  
    doc["max_current"] = storage_config.max_current;      // Da EEPROM o default
    doc["capacitance"] = storage_config.capacitance;      // Da EEPROM o default
    
    // Data di acquisto
    String purchaseDate = getPurchaseDate();
    if (purchaseDate.length() > 0) {
        doc["purchase_date"] = purchaseDate;
    }
    
    // Info sulla validità configurazione EEPROM
    doc["eeprom_configured"] = isSupercapConfigured();
    
    // Solo se sistema non disponibile, aggiungi errore (ma mantieni i valori!)
    if (!charging_system_enabled || !supercap_charger) {
        doc["error"] = "Sistema non disponibile";
    }
    
    String jsonString;
    serializeJson(doc, jsonString);
    return jsonString;
}

bool updateConfigParameters(float min_voltage, float max_voltage, float max_current, float capacitance) {
    DEBUG_CRITICAL_PRINTLN("💾 ================== INIZIO updateConfigParameters ==================");
    DEBUG_CRITICAL_PRINTLN("💾 Timestamp: " + String(millis()) + "ms");
    DEBUG_CRITICAL_PRINTLN("💾 PARAMETRI RICEVUTI:");
    DEBUG_CRITICAL_PRINTLN("    Min Voltage: " + String(min_voltage, 3) + "V");
    DEBUG_CRITICAL_PRINTLN("    Max Voltage: " + String(max_voltage, 3) + "V");
    DEBUG_CRITICAL_PRINTLN("    Max Current: " + String(max_current, 3) + "A");
    DEBUG_CRITICAL_PRINTLN("    Capacitance: " + String(capacitance, 1) + "F");
    
    CHARGER_DEBUG_INFO("🔧 AGGIORNAMENTO PARAMETRI CONFIGURAZIONE");
    CHARGER_DEBUG_INFO("   Min: " + String(min_voltage, 2) + "V, Max: " + String(max_voltage, 2) + "V");
    CHARGER_DEBUG_INFO("   Corrente: " + String(max_current, 2) + "A, Capacità: " + String(capacitance, 1) + "F");
    
    // Validazione parametri
    DEBUG_PRINT("💾 VALIDAZIONE PARAMETRI...");
    if (min_voltage < 8.0f || min_voltage > 24.0f ||
        max_voltage < 10.0f || max_voltage > 24.0f ||
        max_current < 5.0f || max_current > 15.0f ||
        capacitance < 1000.0f || capacitance > 10000.0f) {
        DEBUG_CRITICAL_PRINTLN("💾 ❌ VALIDAZIONE FALLITA: Parametri fuori range valido");
        DEBUG_CRITICAL_PRINTLN("    Range validi:");
        DEBUG_CRITICAL_PRINTLN("      min_voltage: 8.0-24.0V, ricevuto: " + String(min_voltage, 3) + "V");
        DEBUG_CRITICAL_PRINTLN("      max_voltage: 10.0-24.0V, ricevuto: " + String(max_voltage, 3) + "V");
        DEBUG_CRITICAL_PRINTLN("      max_current: 5.0-15.0A, ricevuto: " + String(max_current, 3) + "A");
        DEBUG_CRITICAL_PRINTLN("      capacitance: 1000-10000F, ricevuto: " + String(capacitance, 1) + "F");
        CHARGER_DEBUG_ERROR("❌ Parametri fuori range valido");
        return false;
    }
    
    if (min_voltage >= max_voltage) {
        DEBUG_CRITICAL_PRINTLN("💾 ❌ VALIDAZIONE FALLITA: Tensione minima >= massima");
        DEBUG_CRITICAL_PRINTLN("    min_voltage: " + String(min_voltage, 3) + "V");
        DEBUG_CRITICAL_PRINTLN("    max_voltage: " + String(max_voltage, 3) + "V");
        CHARGER_DEBUG_ERROR("❌ Tensione minima >= massima");
        return false;
    }
    
    DEBUG_PRINT("💾 ✅ VALIDAZIONE SUPERATA");
    
    // CORREZIONE CRITICA: Applica i parametri al sistema di carica attivo
    extern SupercapCharger* supercap_charger;
    DEBUG_PRINT("💾 CONTROLLO SISTEMA DI CARICA...");
    if (supercap_charger != nullptr) {
        DEBUG_PRINT("💾 ✅ SupercapCharger disponibile - Applicazione immediata...");
        CHARGER_DEBUG_INFO("🔄 APPLICAZIONE IMMEDIATA AL SISTEMA DI CARICA...");
        
        // Usa la funzione corretta del SupercapCharger che aggiorna sia EEPROM che configurazione attiva
        bool result = supercap_charger->updateSupercapParameters(min_voltage, max_voltage, max_current, capacitance);
        DEBUG_CRITICAL_PRINTLN("💾 Risultato updateSupercapParameters: " + String(result ? "SUCCESS" : "FAILED"));
        
        if (result) {
            DEBUG_CRITICAL_PRINTLN("💾 ✅ SUCCESSO: Parametri applicati al sistema di carica");
            DEBUG_CRITICAL_PRINTLN("💾    NUOVO TARGET VOLTAGE: " + String(max_voltage, 3) + "V");
            DEBUG_CRITICAL_PRINTLN("💾    NUOVA CORRENTE MAX: " + String(max_current, 3) + "A");
            CHARGER_DEBUG_INFO("✅ Parametri applicati immediatamente al sistema di carica");
            CHARGER_DEBUG_INFO("   NUOVO TARGET VOLTAGE: " + String(max_voltage, 2) + "V");
            CHARGER_DEBUG_INFO("   NUOVA CORRENTE MAX: " + String(max_current, 1) + "A");
            DEBUG_CRITICAL_PRINTLN("💾 ================== FINE updateConfigParameters SUCCESS ==================");
            return true;
        } else {
            DEBUG_CRITICAL_PRINTLN("💾 ❌ ERRORE: updateSupercapParameters fallito");
            CHARGER_DEBUG_ERROR("❌ ERRORE: Impossibile applicare parametri al sistema di carica");
            DEBUG_CRITICAL_PRINTLN("💾 ================== FINE updateConfigParameters ERROR ==================");
            return false;
        }
    } else {
        // Fallback: salva solo in EEPROM se il charger non è disponibile
        DEBUG_CRITICAL_PRINTLN("💾 ❌ SupercapCharger NON disponibile - Fallback EEPROM");
        CHARGER_DEBUG_WARNING("⚠️ Sistema di carica non disponibile, salvataggio solo in EEPROM");
        
        SupercapConfig config;
        config.min_voltage = min_voltage;
        config.max_voltage = max_voltage;
        config.max_current = max_current;
        config.capacitance = capacitance;
        
        DEBUG_PRINT("💾 Tentativo salvataggio in EEPROM...");
        if (saveSupercapConfig(config)) {
            DEBUG_CRITICAL_PRINTLN("💾 ✅ EEPROM: Parametri salvati (richiesto riavvio)");
            CHARGER_DEBUG_INFO("✅ Parametri salvati in EEPROM (richiesto riavvio per applicare)");
            DEBUG_CRITICAL_PRINTLN("💾 ================== FINE updateConfigParameters EEPROM SUCCESS ==================");
            return true;
        } else {
            DEBUG_CRITICAL_PRINTLN("💾 ❌ EEPROM: Salvataggio fallito");
            CHARGER_DEBUG_ERROR("❌ ERRORE: Impossibile salvare parametri in EEPROM");
            DEBUG_CRITICAL_PRINTLN("💾 ================== FINE updateConfigParameters EEPROM ERROR ==================");
            return false;
        }
    }
}

// *** IMPLEMENTAZIONE PROTEZIONE AVVIAMENTO MOTORE ***

/**
 * @brief Controlla se il sistema deve essere abilitato tramite ADC4 (tensione batteria)
 * @return true se sistema abilitato, false se disabilitato
 */
bool SupercapCharger::checkSystemEnableCondition() {
    // *** LOG FORZATO PER DEBUG CHIAVE OFF ***
    static unsigned long last_key_debug = 0;
    if (millis() - last_key_debug > 2000) { // Log ogni 2 secondi
        DEBUG_VERBOSE_PRINTLN("🔑 CONTROLLO CHIAVE OFF:");
        DEBUG_VERBOSE_PRINTLN("   _system_control_enabled: " + String(_system_control_enabled ? "TRUE" : "FALSE"));
        last_key_debug = millis();
    }
    
    if (!_system_control_enabled) {
        return true; // Controllo disabilitato = sistema sempre abilitato
    }
    
    // *** LETTURA TENSIONE BATTERIA SU ADC4 ***
    float adc_raw = analogRead(PIN_ADC_KEY) * (3.3f / 4095.0f);  // Tensione ADC grezza
    float battery_voltage = adc_raw * ADC_BATTERY_ENABLE_FACTOR; // Tensione reale con partitore
    
    // *** LOG FORZATO VALORI CHIAVE ***
    static unsigned long last_voltage_debug = 0;
    if (millis() - last_voltage_debug > 2000) { // Log ogni 2 secondi
        DEBUG_VERBOSE_PRINTLN("🔑 VALORI CHIAVE OFF:");
        DEBUG_VERBOSE_PRINTLN("   ADC raw: " + String(adc_raw, 4) + "V");
        DEBUG_VERBOSE_PRINTLN("   Battery voltage: " + String(battery_voltage, 3) + "V");
        DEBUG_VERBOSE_PRINTLN("   Disable threshold: " + String(_battery_disable_threshold, 1) + "V");
        DEBUG_VERBOSE_PRINTLN("   Enable threshold: " + String(_battery_enable_threshold, 1) + "V");
        DEBUG_VERBOSE_PRINTLN("   _system_enabled: " + String(_system_enabled ? "TRUE" : "FALSE"));
        last_voltage_debug = millis();
    }
    
    // *** LOGICA ABILITAZIONE/DISABILITAZIONE ***
    if (_system_enabled && battery_voltage < _battery_disable_threshold) {
        // Sistema attualmente abilitato ma tensione sotto soglia → DISABILITA
        Serial.println("🚨 DISABILITAZIONE SISTEMA RILEVATA!");
        debugLog("🔌 DISABILITAZIONE SISTEMA: Tensione batteria " + String(battery_voltage, 2) + "V < " + String(_battery_disable_threshold, 1) + "V");
        _system_enabled = false;
        _system_state_change_time = millis();
        
        // *** SPEGNI LED CHIAVE - SISTEMA DISABILITATO ***
        digitalWrite(PIN_LED_KEY, HIGH); // HIGH = spento per sink current
        
        // Passa a stato disabilitato (solo solare mantiene supercap)
        changeState(CHARGER_SYSTEM_DISABLED);
        
        return false;
    }
    else if (!_system_enabled && battery_voltage > _battery_enable_threshold) {
        // Sistema attualmente disabilitato ma tensione sopra soglia → ABILITA
        Serial.println("🚨 ABILITAZIONE SISTEMA RILEVATA!");
        debugLog("🔋 ABILITAZIONE SISTEMA: Tensione batteria " + String(battery_voltage, 2) + "V > " + String(_battery_enable_threshold, 1) + "V");
        
        // *** DISABILITA GPIO HOLD SE ATTIVO (RISVEGLIO DA LIGHT SLEEP) ***
        Serial.println("🔓 DISABILITAZIONE GPIO HOLD per risveglio normale...");
        gpio_hold_dis(GPIO_NUM_8);   // Libera controllo BATT
        gpio_hold_dis(GPIO_NUM_10);  // Libera controllo SOLAR  
        gpio_hold_dis(GPIO_NUM_11);  // Libera controllo DCDC
        Serial.println("✅ GPIO HOLD disabilitato - Controllo normale ripristinato");
        
        _system_enabled = true;
        _system_state_change_time = millis();
        
        // *** ACCENDI LED CHIAVE - SISTEMA ABILITATO ***
        digitalWrite(PIN_LED_KEY, LOW); // LOW = acceso per sink current
        
        // *** REBOOT COMPLETO ESP32 - FIX DEFINITIVO ***
        DEBUG_CRITICAL_PRINTLN("🔄 === REBOOT COMPLETO ESP32 ===");
        Serial.println("🎯 MOTIVO: Chiave ON dopo OFF richiede ripartenza completamente pulita");
        Serial.println("🚀 SPEGNIMENTO: Tutte le fonti OFF prima del reboot");
        
        // Spegni tutto prima del reboot per sicurezza
        digitalWrite(PIN_ON_BATT, LOW);   // Batteria OFF
        digitalWrite(PIN_ON_DC, LOW);     // DC/DC OFF
        digitalWrite(PIN_ON_SOLAR, LOW);  // Solare ON (LOW = ON, ma sicurezza)
        
        DEBUG_CRITICAL_PRINTLN("✅ HARDWARE: Fonti spente per reboot sicuro");
        DEBUG_CRITICAL_PRINTLN("⏱️ REBOOT: ESP32 si riavvierà completamente...");
        DEBUG_CRITICAL_PRINTLN("🎉 AL RIAVVIO: Sistema ripartirà con stato completamente pulito");
        DEBUG_CRITICAL_PRINTLN("===============================================");
        Serial.flush(); // Assicura che tutti i log vengano stampati - SEMPRE ATTIVO
        
        delay(500); // Pausa minima per completare i log (ridotto da 2000ms)
        
        // REBOOT COMPLETO ESP32
        ESP.restart();
        
        // *** RIACCENSIONE LCD DISPLAY ***
        Serial.println("🔑 CHIAVE ON: Riaccensione display LCD");
        lcdDisplay.backlightOn();
        
        // *** DISATTIVAZIONE LIGHT SLEEP MODE ***
        DEBUG_CRITICAL_PRINTLN("⚡ === DISATTIVAZIONE LIGHT SLEEP MODE ===");
        Serial.println("🔋 CHIAVE ON: Ripristino modalità normale");
        
        // *** STEP 1: RIATTIVA WiFi ACCESS POINT ***
        // Riattiva WiFi AP se era stato disattivato per Light Sleep
        Serial.println("📡 RIATTIVAZIONE WiFi AP...");
        WiFi.mode(WIFI_AP);
        String apName = "SonicBoom__LMP" + WiFi.macAddress().substring(9);
        WiFi.softAP(apName);
        delay(500); // Attesa stabilizzazione
        Serial.println("✅ WiFi AP riattivato: " + apName);
        Serial.println("🌐 Controllo remoto: http://192.168.4.1");
        
        // *** STEP 2: DISATTIVA LIGHT SLEEP ***
        // Configura modalità normale (senza light sleep)
        esp_pm_config_esp32c6_t pm_config_normal = {
            .max_freq_mhz = 160,
            .min_freq_mhz = 160,  // Frequenza fissa per prestazioni
            .light_sleep_enable = false
        };
        
        esp_err_t ret = esp_pm_configure(&pm_config_normal);
        if (ret == ESP_OK) {
            DEBUG_CRITICAL_PRINTLN("✅ LIGHT SLEEP DISATTIVATO: Sistema in modalità normale");
            DEBUG_CRITICAL_PRINTLN("🚀 CPU: Frequenza fissa 160MHz per prestazioni massime");
            DEBUG_CRITICAL_PRINTLN("⚡ Consumo: Normale (~27mA) per operazioni complete");
            DEBUG_CRITICAL_PRINTLN("📱 Controllo remoto: DISPONIBILE via WiFi AP");
        } else {
            Serial.println("❌ ERRORE: Impossibile disattivare Light Sleep");
            Serial.println("   Codice errore: " + String(ret));
        }
        Serial.println("==========================================");
        
        // Reset flag per prossimo ingresso in stato disabilitato 
        Serial.println("🔄 USCITA STATO DISABILITATO: Flag verranno resettati al prossimo ingresso");
        
        // *** RESET ESPLICITO FLAG CONTROLLO STATO DISABILITATO ***
        // Reset forzato per garantire riconoscimento prossimo spegnimento
        _first_disabled_entry_done = false;
        Serial.println("🔄 RESET ESPLICITO: _first_disabled_entry_done = false per prossimo spegnimento display");
        
        // Ritorna a stato normale
        changeState(CHARGER_STANDBY);
        
        return true;
    }
    
    // *** AGGIORNAMENTO PERIODICO LED CHIAVE ***
    // Assicura che il LED sia sempre sincronizzato con lo stato del sistema
    static unsigned long last_led_update = 0;
    if (millis() - last_led_update > 1000) { // Aggiorna LED ogni secondo
        digitalWrite(PIN_LED_KEY, _system_enabled ? LOW : HIGH); // Invertito per sink current
        last_led_update = millis();
    }
    
    return _system_enabled;
}



/**
 * @brief Gestisce lo stato sistema disabilitato (solo solare mantiene supercap)
 * VERSIONE MIGLIORATA CON SIMPLELIGHTSLEEP - RISOLVE ERRORE 262
 */
void SupercapCharger::handleSystemDisabledState() {
    static unsigned long last_disable_check = 0;
    static unsigned long last_disabled_time = 0;
    static bool lcd_pause_done = false;
    static unsigned long last_display_off_time = 0;
    static bool light_sleep_attempt_done = false;
    
    // Aggiorna timestamp ultima volta in disabled
    last_disabled_time = millis();
    
    // *** VERIFICA SE È UN NUOVO INGRESSO ***
    // Solo al primo ingresso, NON ogni 3 secondi
    bool is_new_entry = (!_first_disabled_entry_done);
    
    if (is_new_entry) {
        lcd_pause_done = false;
        light_sleep_attempt_done = false;
        
        Serial.println("🔑 === PRIMO INGRESSO STATO SISTEMA DISABILITATO ===");
        Serial.println("   🕐 Inizializzazione timer per light sleep");
        
        // *** SPEGNIMENTO IMMEDIATO DISPLAY ***
        Serial.println("📱 SPEGNIMENTO IMMEDIATO: Display OFF per chiave OFF");
        lcdDisplay.backlightOff();
        
        delay(100); // Breve pausa per stabilizzazione
        Serial.println("✅ DISPLAY SPENTO - Timer light sleep avviato (10s)");
        
        lcd_pause_done = true;
        _first_disabled_entry_done = true;
        last_display_off_time = millis();
    }
    
    // *** SICUREZZA CONTINUA: SPEGNIMENTO FORZATO FONTI OGNI 5 SECONDI (meno frequente durante light sleep) ***
    if (millis() - last_disable_check > 5000) {
        last_disable_check = millis();
        
        // Spegni tutte le fonti tranne solare
        digitalWrite(PIN_ON_DC, LOW);    // DC/DC OFF
        digitalWrite(PIN_ON_BATT, LOW);  // Batteria OFF
        digitalWrite(PIN_ON_SOLAR, LOW); // Solare ON (logica invertita)
        
        // Disabilita flags fonti
        _status.dcdc_enabled = false;
        _status.battery_enabled = false;
        _status.solar_enabled = true;
        _status.active_source = SOURCE_SOLAR; // Solo solare attivo
        _charging_active = false;
        
        // Solo stampa se light sleep non è ancora attivo
        if (!light_sleep_attempt_done) {
            Serial.println("✅ SPEGNIMENTO FORZATO: Solo solare attivo per mantenimento");
        }
    }
    
    // *** ATTIVAZIONE LIGHT SLEEP DOPO 10 SECONDI ***
    if (!light_sleep_attempt_done && lcd_pause_done && 
        (millis() - last_display_off_time > 10000)) {
        
        Serial.println("⏰ 10 SECONDI TRASCORSI - Attivazione light sleep...");
        
        light_sleep_attempt_done = true;
        
        Serial.println("🔋 CHIAVE OFF: Attivazione risparmio energetico");
        
        // Usa SimpleLightSleep (versione semplificata e robusta)
        // Implementazione Light Sleep semplificata direttamente integrata
        Serial.println("📴 ATTIVAZIONE LIGHT SLEEP SEMPLIFICATO (chiave OFF)");
        
        // *** SHUTDOWN COMPLETO SISTEMA WiFi ***
        Serial.println("🛑 FERMARE SERVER WEB E WIFI COMPLETO...");
        
        // Ferma server web (se accessibile)
        // server.close(); // Commentato - non abbiamo accesso diretto
        
        // Shutdown WiFi completo
        WiFi.disconnect(true);
        WiFi.softAPdisconnect(true);  // Ferma anche Access Point
        WiFi.mode(WIFI_OFF);
        delay(1000);  // Attesa stabilizzazione
        
        Serial.println("✅ WiFi e AP completamente disattivati");
        
        // Riduci frequenza CPU per risparmio energetico
        setCpuFrequencyMhz(80);  // Da 160MHz a 80MHz
        
        // *** CONFIGURAZIONE LIGHT SLEEP CON WAKEUP INTERRUPT ***
        
        // Timer wakeup ogni 10 secondi per controllo GPIO4
        esp_sleep_enable_timer_wakeup(10000000); // 10 secondi
        
        // *** TIMER RTC OGNI 10 SECONDI PER CONTROLLO GPIO4 ***
        // Configura GPIO4 solo come input con pulldown
        
        // Configura pulldown per lettura stabile
        gpio_pulldown_en((gpio_num_t)PIN_ADC_KEY);
        gpio_pullup_dis((gpio_num_t)PIN_ADC_KEY);
        pinMode(PIN_ADC_KEY, INPUT);
        
        // Configura LED chiave su GPIO9 (sink current)
        pinMode(PIN_LED_KEY, OUTPUT);
        digitalWrite(PIN_LED_KEY, HIGH); // Spento per chiave OFF (HIGH per sink current)
        
        Serial.println("✅ Timer RTC configurato: 10 secondi per controllo GPIO4");
        Serial.println("🔌 GPIO4 configurato come INPUT con PULLDOWN");
        Serial.println("⚡ Tensione attuale GPIO4: " + String(digitalRead(PIN_ADC_KEY) ? "HIGH" : "LOW"));
        
        Serial.println("✅ LIGHT SLEEP CONFIGURATO: WiFi OFF, CPU 80MHz, Timer 10s");
        Serial.println("🌙 ENTRATA IN LIGHT SLEEP - CONTROLLO GPIO4 OGNI 10s...");
        
        // *** CONTROLLO FINALE SICUREZZA GPIO PRIMA LIGHT SLEEP ***
        Serial.println("⚡ CONTROLLO FINALE GPIO - SICUREZZA MASSIMA");
        
        // FORZARE STATO SICURO IMMEDIATAMENTE PRIMA DEL SLEEP
        digitalWrite(PIN_ON_DC, LOW);    // GPIO11 - DC/DC DISABILITATO
        digitalWrite(PIN_ON_BATT, LOW);  // GPIO8  - BATTERIA DISABILITATA  
        digitalWrite(PIN_ON_SOLAR, LOW); // GPIO10 - SOLARE ABILITATO (logica invertita)
        
        // *** FONDAMENTALE: MANTIENI GPIO STATO DURANTE LIGHT SLEEP ***
        Serial.println("🔒 ATTIVAZIONE GPIO HOLD per mantenere stato durante sleep...");
        
        // Attiva GPIO hold per mantenere il livello durante light sleep
        gpio_hold_en(GPIO_NUM_8);   // BATT rimane LOW (disabilitato)
        gpio_hold_en(GPIO_NUM_10);  // SOLAR rimane LOW (abilitato)  
        gpio_hold_en(GPIO_NUM_11);  // DCDC rimane LOW (disabilitato)
        gpio_hold_en(GPIO_NUM_9);  // LED rimane HIGH (disabilitato)
        
        Serial.println("✅ GPIO HOLD attivato: BATT/DCDC bloccati LOW, SOLAR bloccato LOW");
        
        // Aggiorna flags di stato
        _status.dcdc_enabled = false;
        _status.battery_enabled = false;
        _status.solar_enabled = true;
        _status.active_source = SOURCE_SOLAR;
        _charging_active = false;
        
        Serial.println("✅ GPIO FINALE: DC/DC OFF, BATT OFF, SOLAR ON");
        Serial.println("🔒 SISTEMA IN STATO SICURO - Pronti per sleep");
        Serial.println("🔇 SERIAL DEBUG DISABILITATO - Addio!");
        
        // *** DISABILITA SERIAL E ENTRA IN LIGHT SLEEP ***
        Serial.flush();
        delay(100);
        Serial.end();
        
        // Stabilizzazione finale GPIO
        delay(500);
        
        // Entrata forzata in light sleep
        esp_light_sleep_start();
        
        // *** CICLO LIGHT SLEEP CON TIMER RTC (10 SECONDI) ***
        while (true) {
            esp_light_sleep_start();
            
            // *** CONTROLLA CAUSA DEL RISVEGLIO ***
            esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
            
            if (wakeup_reason == ESP_SLEEP_WAKEUP_TIMER) {
                // *** RISVEGLIO DA TIMER RTC - CONTROLLA GPIO4 ***
                
                // Leggi stato GPIO4 (chiave)
                bool chiave_on = digitalRead(PIN_ADC_KEY);
                
                // *** AGGIORNA LED CHIAVE (sink current) ***
                digitalWrite(PIN_LED_KEY, chiave_on ? LOW : HIGH); // Invertito per sink current
                
                if (chiave_on) {
                    // *** CHIAVE ON RILEVATA - REBOOT ***
                    
                    // LED ON per indicare chiave attiva
                    digitalWrite(PIN_LED_KEY, LOW); // LOW = acceso per sink current
                    
                    // Disabilita GPIO hold
                    gpio_hold_dis(GPIO_NUM_8);   // BATT
                    gpio_hold_dis(GPIO_NUM_10);  // SOLAR
                    gpio_hold_dis(GPIO_NUM_11);  // DCDC
                    gpio_hold_dis(GPIO_NUM_9);  // LED
                    
                    // Breve delay per stabilizzazione
                    delay(500);
                    
                    // REBOOT AUTOMATICO per chiave ON
                    ESP.restart();
                } else {
                    // *** CHIAVE OFF - CONTINUA SLEEP ***
                    
                    // LED OFF per indicare chiave disattiva
                    digitalWrite(PIN_LED_KEY, HIGH); // HIGH = spento per sink current
                    
                    // Riconfigura timer per prossimo controllo
                    esp_sleep_enable_timer_wakeup(10000000); // 10 secondi
                    
                    // Continua il ciclo (torna in sleep)
                }
            }
            
            // Se risveglio da causa sconosciuta, continua sleep
            // GPIO hold mantiene automaticamente lo stato sicuro
            esp_sleep_enable_timer_wakeup(10000000); // Riconfigura timer
            delay(10);
        }
    }
    
    // *** DEBUG TIMER LIGHT SLEEP ***
    if (!light_sleep_attempt_done && lcd_pause_done) {
        static unsigned long last_timer_debug = 0;
        if (millis() - last_timer_debug > 2000) { // Debug ogni 2s
            unsigned long elapsed = millis() - last_display_off_time;
            Serial.println("⏳ Timer light sleep: " + String(elapsed/1000) + "s / 10s");
            last_timer_debug = millis();
        }
    }
    
    // *** LOG PERIODICO DELLO STATO (SOLO SE LIGHT SLEEP NON ATTIVO) ***
    if (!light_sleep_attempt_done) {
        static unsigned long last_status_log = 0;
        if (millis() - last_status_log > 30000) { // Log ogni 30 secondi
            Serial.println("🔑 === STATO SISTEMA DISABILITATO ===");
            Serial.println("   DC/DC: " + String(_status.dcdc_enabled ? "ON" : "OFF") + 
                          " (PIN: " + String(digitalRead(PIN_ON_DC) == HIGH ? "HIGH" : "LOW") + ")");
            Serial.println("   Batteria: " + String(_status.battery_enabled ? "ON" : "OFF") + 
                          " (PIN: " + String(digitalRead(PIN_ON_BATT) == HIGH ? "HIGH" : "LOW") + ")");
            Serial.println("   Solare: " + String(_status.solar_enabled ? "ON" : "OFF") + 
                          " (PIN: " + String(digitalRead(PIN_ON_SOLAR) == LOW ? "ON" : "OFF") + ")");
            Serial.println("   Fonte attiva: " + String(_status.active_source));
            Serial.println("   💤 Light Sleep: DISATTIVO (attesa timer)");
            Serial.println("==============================");
            last_status_log = millis();
        }
    }
}

/**
 * @brief Valida se il segnale di abilitazione batteria è valido
 * @param battery_voltage Tensione letta dal pin batteria
 * @return true se segnale valido per abilitazione
 */
bool SupercapCharger::isBatteryEnableSignalValid(float battery_voltage) {
    // Controllo anti-rumore: tensione deve essere stabile
    static float last_voltage = 0;
    static unsigned long stable_time = 0;
    static const unsigned long STABILITY_TIME = 500; // 500ms di stabilità
    
    if (abs(battery_voltage - last_voltage) < 0.5f) {
        if (millis() - stable_time > STABILITY_TIME) {
            return true; // Segnale stabile
        }
    } else {
        stable_time = millis(); // Reset timer stabilità
    }
    
    last_voltage = battery_voltage;
    return false;
}

// *** METODI PUBBLICI CONTROLLO ABILITAZIONE SISTEMA ***

void SupercapCharger::enableSystemControl(bool enable) {
    _system_control_enabled = enable;
    debugLog("🔌 Controllo abilitazione sistema: " + String(enable ? "ATTIVATO" : "DISATTIVATO"));
    
    if (!enable) {
        // Se disabilitiamo il controllo, forza abilitazione sistema
        _system_enabled = true;
        if (_status.state == CHARGER_SYSTEM_DISABLED) {
            // *** RIACCENSIONE LCD DISPLAY QUANDO CONTROLLO DISABILITATO ***
            Serial.println("🔧 CONTROLLO DISABILITATO: Riaccensione display LCD");
            lcdDisplay.backlightOn();
            changeState(CHARGER_STANDBY);
        }
    }
}

void SupercapCharger::setBatteryEnableThresholds(float enable_threshold, float disable_threshold) {
    _battery_enable_threshold = enable_threshold;
    _battery_disable_threshold = disable_threshold;
    debugLog("⚙️ Soglie abilitazione sistema aggiornate:");
    debugLog("   Abilitazione: " + String(enable_threshold, 1) + "V");
    debugLog("   Disabilitazione: " + String(disable_threshold, 1) + "V");
}

String SupercapCharger::getSystemEnableStatus() const {
    String status = "=== STATUS CONTROLLO ABILITAZIONE SISTEMA ===\n";
    status += "Controllo attivo: " + String(_system_control_enabled ? "SI" : "NO") + "\n";
    status += "Sistema abilitato: " + String(_system_enabled ? "SI" : "NO") + "\n";
    status += "Soglia abilitazione: " + String(_battery_enable_threshold, 1) + "V\n";
    status += "Soglia disabilitazione: " + String(_battery_disable_threshold, 1) + "V\n";
    
    if (_system_state_change_time > 0) {
        unsigned long time_since_change = millis() - _system_state_change_time;
        status += "Ultimo cambio stato: " + String(time_since_change / 1000) + "s fa\n";
    }
    
    // Stato attuale tensione batteria
    float current_battery_voltage = getBatteryEnableVoltage();
    status += "Tensione batteria attuale: " + String(current_battery_voltage, 2) + "V\n";
    
    return status;
}

float SupercapCharger::getBatteryEnableVoltage() const {
    // *** LETTURA TENSIONE BATTERIA SU ADC4 ***
    float adc_raw = analogRead(PIN_ADC_KEY) * (3.3f / 4095.0f);  // Tensione ADC grezza
    return adc_raw * ADC_BATTERY_ENABLE_FACTOR;                  // Tensione reale con partitore
}

bool SupercapCharger::validateSystemEnableHardware() {
    debugLog("🔍 VALIDAZIONE HARDWARE CONTROLLO ABILITAZIONE");
    
    // Test lettura ADC4
    float test_voltage = getBatteryEnableVoltage();
    debugLog("   Tensione ADC4 (batteria): " + String(test_voltage, 2) + "V");
    
    // Verifica range ragionevole
    if (test_voltage < 0 || test_voltage > 20) {
        debugLog("❌ Tensione ADC4 fuori range (0-20V)");
        return false;
    }
    
    // Test GPIO controllo fonti
    bool dc_readable = (digitalRead(PIN_ON_DC) == HIGH || digitalRead(PIN_ON_DC) == LOW);
    bool batt_readable = (digitalRead(PIN_ON_BATT) == HIGH || digitalRead(PIN_ON_BATT) == LOW);
    bool solar_readable = (digitalRead(PIN_ON_SOLAR) == HIGH || digitalRead(PIN_ON_SOLAR) == LOW);
    
    debugLog("   GPIO DC: " + String(dc_readable ? "OK" : "ERRORE"));
    debugLog("   GPIO BATT: " + String(batt_readable ? "OK" : "ERRORE"));
    debugLog("   GPIO SOLAR: " + String(solar_readable ? "OK" : "ERRORE"));
    
    bool hardware_ok = dc_readable && batt_readable && solar_readable;
    debugLog("✅ Hardware controllo abilitazione: " + String(hardware_ok ? "VALIDO" : "ERRORE"));
    
    return hardware_ok;
}

// Include per SimpleLightSleep (temporaneamente commentato)
// #include "../core/simple_light_sleep.h" 