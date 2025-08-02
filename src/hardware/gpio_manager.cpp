/**
 * @file gpio_manager.cpp
 * @brief Implementazione della gestione dei pin GPIO
 * @author Marcello Mangione
 * @date 2023
 * 
 * Implementazione delle funzioni per l'inizializzazione e la gestione
 * dei pin GPIO dell'ESP32-C6 utilizzati dal sistema Sonic_Boom.
 */

#include "gpio_manager.h"
#include "../core/config.h"
#include "adc_manager.h"
#include <Arduino.h>

/**
 * @brief Inizializza tutti i pin GPIO definiti in config.h
 * 
 * Questa funzione configura tutti i pin GPIO utilizzati dal sistema,
 * impostando la modalità (input/output) e lo stato iniziale.
 */
void initializeGPIO() {
    Serial.println("Inizializzazione GPIO...");
    
    // Inizializza i vari gruppi di pin
    initSPIPins();
    initTempSensorPins();
    initPowerControlPins();
    initADCPins();
    initUIPins();
    
    Serial.println("Inizializzazione GPIO completata");
}

/**
 * @brief Inizializza i pin SPI per i potentiometri digitali
 * 
 * Configura i pin utilizzati per la comunicazione SPI con i
 * potentiometri digitali MCP4161.
 */
void initSPIPins() {
    Serial.println("- Inizializzazione pin SPI");
    
    // Configura pin SPI come output
    pinMode(PIN_SCLK, OUTPUT);
    pinMode(PIN_MOSI, OUTPUT);
    pinMode(PIN_MISO, INPUT);
    pinMode(PIN_CS1, OUTPUT);
    pinMode(PIN_CS2, OUTPUT);
    
    // Imposta stato iniziale
    digitalWrite(PIN_CS1, HIGH); // CS inattivo
    digitalWrite(PIN_CS2, HIGH); // CS inattivo
    digitalWrite(PIN_SCLK, LOW);
    digitalWrite(PIN_MOSI, LOW);
}

/**
 * @brief Inizializza i pin per i sensori di temperatura (OneWire)
 * 
 * Configura il pin utilizzato per la comunicazione OneWire con
 * i sensori di temperatura.
 */
void initTempSensorPins() {
    Serial.println("- Inizializzazione pin sensori temperatura");
    
    // Per OneWire non è necessaria una configurazione GPIO speciale
    // in quanto la libreria OneWire gestirà la configurazione
    // Il pin verrà configurato quando si inizializza la libreria OneWire
}

/**
 * @brief Inizializza i pin di controllo alimentazione
 * 
 * Configura i pin utilizzati per controllare le sorgenti di
 * alimentazione (batteria, pannello solare, alimentatore DC).
 */
void initPowerControlPins() {
    Serial.println("- Inizializzazione pin controllo alimentazione");
    
    // Configura pin controllo alimentazione come output
    pinMode(PIN_ON_BATT, OUTPUT);
    pinMode(PIN_ON_SOLAR, OUTPUT);
    pinMode(PIN_ON_DC, OUTPUT);
    
    // Imposta stato iniziale (tutte le fonti disattivate)
    digitalWrite(PIN_ON_BATT, LOW);    // LOW disabilita la batteria
    digitalWrite(PIN_ON_SOLAR, HIGH);   // HIGH disabilita il pannello solare
    digitalWrite(PIN_ON_DC, LOW);       // LOW disabilita il DC-DC
    
}

/**
 * @brief Inizializza i pin ADC per le misurazioni
 * 
 * Configura i pin ADC utilizzati per misurare tensioni e correnti.
 * Utilizza il modulo ADCManager per la lettura e gestione dei valori
 * considerando il partitore resistivo (49k/11k).
 */
void initADCPins() {
    Serial.println("- Inizializzazione pin ADC");
    
    // Inizializza il gestore ADC
    if (ADCManager::init()) {
        Serial.println("  Gestore ADC inizializzato correttamente");
        // Mostra i valori iniziali letti
        ADCManager::printValues();
    } else {
        Serial.println("  Errore nell'inizializzazione del gestore ADC");
    }
}

/**
 * @brief Inizializza i pin dell'interfaccia utente
 * 
 * Configura i pin utilizzati per i pulsanti e il display I2C.
 */
void initUIPins() {
    Serial.println("- Inizializzazione pin interfaccia utente");
    
#if ENABLE_LCD_AND_KEYS
    // Configura pin pulsanti come input con pull-up
    pinMode(PIN_KEY1, INPUT_PULLUP);
    pinMode(PIN_KEY2, INPUT_PULLUP);
    Serial.println("  Pin tasti KEY1 e KEY2 configurati");
    
    // Per I2C, utilizziamo la libreria Wire che inizializzerà i pin
    // quando viene chiamata Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL)
    Serial.println("  Pin I2C per display LCD configurati");
    
    // Configura LED indicatore stato chiave (sink current: LOW=acceso, HIGH=spento)
    pinMode(PIN_LED_KEY, OUTPUT);
    digitalWrite(PIN_LED_KEY, HIGH); // Inizializza spento (HIGH per sink current)
    Serial.println("  Pin LED chiave (GPIO9) configurato - sink current");
#else
    Serial.println("  Pin tasti e display I2C SALTATI (ENABLE_LCD_AND_KEYS = false)");
#endif
}

/**
 * @brief Attiva l'alimentazione tramite DC-DC
 * 
 * Attiva il convertitore DC-DC inviando un segnale HIGH al pin PIN_ON_DC.
 * Il pin è collegato alla base di un transistor 2N2222 che chiude a massa
 * il controllo del DC-DC quando attivato, abilitandone il funzionamento.
 * 
 * @see Il datasheet del DC-DC è disponibile in docs/datasheets/power/i7c_20a_spec.pdf
 * @return bool true se il DC-DC è stato attivato correttamente
 */
bool enableDCDC() {
    unsigned long start = millis();
    Serial.print("DEBUG TIMING: [T+0ms] Inizio enableDCDC()");
    
    Serial.println("Attivazione alimentazione DC-DC");
    digitalWrite(PIN_ON_DC, HIGH);  // HIGH attiva il transistor che chiude a massa il controllo
    
    unsigned long afterWrite = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(afterWrite - start);
    Serial.println("ms] Comando GPIO inviato, eseguendo delay");
    
    // Verifica che sia stato effettivamente attivato
    delay(10); // Piccola pausa per assicurarsi che l'output abbia effetto
    
    unsigned long afterDelay = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(afterDelay - start);
    Serial.print("ms] Delay completato, verificando stato... ");
    
    bool result = isDCDCEnabled();
    
    unsigned long end = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(end - start);
    Serial.print("ms] Fine enableDCDC(), risultato: ");
    Serial.println(result ? "OK" : "FALLITO");
    
    return result;
}

/**
 * @brief Disattiva l'alimentazione tramite DC-DC
 * 
 * Disattiva il convertitore DC-DC inviando un segnale LOW al pin PIN_ON_DC.
 * Il pin è collegato alla base di un transistor 2N2222; quando il pin è LOW,
 * il transistor non conduce e il controllo del DC-DC non è messo a massa,
 * disabilitando il convertitore.
 * 
 * @see Il datasheet del DC-DC è disponibile in docs/datasheets/power/i7c_20a_spec.pdf
 */
void disableDCDC() {
    Serial.println("Disattivazione alimentazione DC-DC");
    digitalWrite(PIN_ON_DC, LOW);  // LOW disattiva il transistor, interrompendo il percorso a massa
}

/**
 * @brief Verifica se l'alimentazione DC-DC è attiva
 * 
 * @return bool true se attiva, false se disattiva
 */
bool isDCDCEnabled() {
    return digitalRead(PIN_ON_DC) == HIGH;
}

/**
 * @brief Attiva l'alimentazione tramite batteria
 * 
 * Attiva l'alimentazione dalla batteria impostando a HIGH il pin PIN_ON_BATT.
 * Con un livello alto viene abilitato il percorso della batteria verso l'uscita.
 * 
 * @return bool true se la batteria è stata attivata correttamente
 */
bool enableBattery() {
    unsigned long start = millis();
    Serial.print("DEBUG TIMING: [T+0ms] Inizio enableBattery()");
    
    Serial.println("Attivazione alimentazione da batteria");
    digitalWrite(PIN_ON_BATT, HIGH);  // HIGH abilita il percorso della batteria
    
    unsigned long afterWrite = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(afterWrite - start);
    Serial.println("ms] Comando GPIO inviato, eseguendo delay");
    
    // Verifica che sia stata effettivamente attivata
    delay(10); // Piccola pausa per assicurarsi che l'output abbia effetto
    
    unsigned long afterDelay = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(afterDelay - start);
    Serial.print("ms] Delay completato, verificando stato... ");
    
    bool result = isBatteryEnabled();
    
    unsigned long end = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(end - start);
    Serial.print("ms] Fine enableBattery(), risultato: ");
    Serial.println(result ? "OK" : "FALLITO");
    
    return result;
}

/**
 * @brief Disattiva l'alimentazione tramite batteria
 * 
 * Disattiva l'alimentazione dalla batteria impostando a LOW il pin PIN_ON_BATT.
 * Con un livello basso viene disabilitato il percorso della batteria verso l'uscita.
 */
void disableBattery() {
    Serial.println("Disattivazione alimentazione da batteria");
    digitalWrite(PIN_ON_BATT, LOW);  // LOW disabilita il percorso della batteria
}

/**
 * @brief Verifica se l'alimentazione da batteria è attiva
 * 
 * @return bool true se attiva, false se disattiva
 */
bool isBatteryEnabled() {
    return digitalRead(PIN_ON_BATT) == HIGH;  // HIGH significa che la batteria è abilitata
}

/**
 * @brief Attiva l'alimentazione tramite pannello solare
 * 
 * Attiva l'alimentazione dal pannello solare impostando a LOW il pin PIN_ON_SOLAR.
 * Con un livello basso viene abilitata l'alimentazione dal pannello solare.
 * 
 * @return bool true se il pannello solare è stato attivato correttamente
 */
bool enableSolar() {
    unsigned long start = millis();
    Serial.print("DEBUG TIMING: [T+0ms] Inizio enableSolar()");
    
    Serial.println("Attivazione alimentazione da pannello solare");
    digitalWrite(PIN_ON_SOLAR, LOW);  // LOW abilita il pannello solare
    
    unsigned long afterWrite = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(afterWrite - start);
    Serial.println("ms] Comando GPIO inviato, eseguendo delay");
    
    // Verifica che sia stato effettivamente attivato
    delay(10); // Piccola pausa per assicurarsi che l'output abbia effetto
    
    unsigned long afterDelay = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(afterDelay - start);
    Serial.print("ms] Delay completato, verificando stato... ");
    
    bool result = isSolarEnabled();
    
    unsigned long end = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(end - start);
    Serial.print("ms] Fine enableSolar(), risultato: ");
    Serial.println(result ? "OK" : "FALLITO");
    
    return result;
}

/**
 * @brief Disattiva l'alimentazione tramite pannello solare
 * 
 * Disattiva l'alimentazione dal pannello solare impostando a HIGH il pin PIN_ON_SOLAR.
 * Con un livello alto viene disabilitata l'alimentazione dal pannello solare.
 */
void disableSolar() {
    Serial.println("Disattivazione alimentazione da pannello solare");
    digitalWrite(PIN_ON_SOLAR, HIGH);  // HIGH disabilita il pannello solare
}

/**
 * @brief Verifica se l'alimentazione da pannello solare è attiva
 * 
 * @return bool true se attiva, false se disattiva
 */
bool isSolarEnabled() {
    return digitalRead(PIN_ON_SOLAR) == LOW;  // LOW significa che il pannello solare è abilitato
}

/**
 * @brief Disattiva tutte le fonti di alimentazione
 * 
 * Disattiva contemporaneamente batteria, pannello solare e DC-DC.
 * Nota: per la batteria HIGH significa abilitato e LOW disabilitato,
 * per il pannello solare LOW significa abilitato e HIGH disabilitato,
 * per il DC-DC HIGH significa abilitato e LOW disabilitato.
 * 
 * @return bool true se tutte le sorgenti sono state disattivate correttamente
 */
bool disableAllPowerSources() {
    unsigned long start = millis();
    Serial.print("DEBUG TIMING: [T+0ms] Inizio disableAllPowerSources()");
    
    Serial.println("Disattivazione di tutte le fonti di alimentazione");
    digitalWrite(PIN_ON_BATT, LOW);    // LOW disabilita la batteria
    digitalWrite(PIN_ON_SOLAR, HIGH);   // HIGH disabilita il pannello solare
    digitalWrite(PIN_ON_DC, LOW);       // LOW disabilita il DC-DC
    
    unsigned long afterWrite = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(afterWrite - start);
    Serial.println("ms] Tutti i comandi GPIO inviati, eseguendo delay");
    
    // Verifica che tutte le sorgenti siano effettivamente disattivate
    delay(10); // Piccola pausa per assicurarsi che gli output abbiano effetto
    
    unsigned long afterDelay = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(afterDelay - start);
    Serial.print("ms] Delay completato, verificando stati... ");
    
    bool allDisabled = !isDCDCEnabled() && !isBatteryEnabled() && !isSolarEnabled();
    
    if (!allDisabled) {
        Serial.println("ATTENZIONE: Alcune sorgenti non sono state disattivate correttamente");
    }
    
    unsigned long end = millis();
    Serial.print("DEBUG TIMING: [T+");
    Serial.print(end - start);
    Serial.print("ms] Fine disableAllPowerSources(), risultato: ");
    Serial.println(allDisabled ? "OK" : "FALLITO");
    
    return allDisabled;
}

/**
 * @brief Imposta la fonte di alimentazione attiva
 * 
 * Disattiva tutte le altre fonti e attiva solo quella specificata
 * 
 * @param source 0 = nessuna, 1 = batteria, 2 = solare, 3 = DC-DC
 */
void setPowerSource(uint8_t source) {
    // Prima disattiviamo tutte le fonti per evitare conflitti
    disableAllPowerSources();
    
    // Poi attiviamo solo quella richiesta
    switch(source) {
        case 0:
            // Nessuna fonte, già disattivate tutte
            Serial.println("Nessuna fonte di alimentazione attiva");
            break;
        case 1:
            // Batteria
            enableBattery();
            break;
        case 2:
            // Pannello solare
            enableSolar();
            break;
        case 3:
            // DC-DC
            enableDCDC();
            break;
        default:
            Serial.println("Fonte di alimentazione non valida");
            break;
    }
}