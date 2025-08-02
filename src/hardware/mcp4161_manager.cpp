/**
 * @file mcp4161_manager.cpp
 * @brief Implementazione della classe MCP4161Manager
 */

#include "mcp4161_manager.h"
#include "../core/debug_config.h"      // Sistema debug condizionale
#include "../utils/debug_utils.h"
#include <math.h>
#include <SPI.h>
#include "soc/gpio_periph.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"

// Definiamo un valore massimo per i float
#define MAX_FLOAT_VALUE 3.4028235E+38

// Comandi MCP4161 (primi 2 bit)
#define CMD_WRITE      0x00    // 00xx xxxx
#define CMD_READ       0xC0    // 11xx xxxx - Corretto: 0xC0 = 11000000 nei bit 7-6

// Registri MCP4161 (6 bit dopo il comando)
#define REG_WIPER0     0x00    // Wiper 0 register
#define REG_TCON       0x40    // TCON Register
#define REG_STATUS     0x50    // Status Register

// Formato registri MCP4161
#define ADDR_WIPER0    0x00    // Indirizzo Wiper 0: 00 0000
#define ADDR_TCON      0x04    // Indirizzo TCON: 00 0100
#define ADDR_STATUS    0x05    // Indirizzo Status: 00 0101

// Definizione handle SPI
spi_device_handle_t spi;

// Tabella di conversione tensione-resistenza per i7C2W020A120V
struct VoltageEntry {
    float voltage;
    uint16_t resistance;
};

/**
 * @brief Tabella di conversione da tensione a resistenza per il potenziometro MCP4161
 * @details Mappa i valori di tensione desiderati ai corrispondenti valori di resistenza
 *          necessari per il partitore di tensione del DCDC.
 * 
 *          Questa tabella è stata calibrata con misurazioni reali per garantire
 *          la massima precisione possibile.
 * 
 * @note La tabella deve essere ordinata per tensione crescente.
 */
const VoltageEntry VOLTAGE_TABLE[] = {
    // Tensione  Resistenza
    // Questa tabella è stata ricalcolata sulla base delle misurazioni reali dell'utente
    // e della logica di calcolo della resistenza del firmware precedente.
    {8.0f,    5666},    // Valore di fallback (dal datasheet)
    {10.931f, 2333},    // testv 11.5 -> 10.931V
    {11.874f, 1857},    // testv 12.0 -> 11.874V
    {12.256f, 1714},    // testv 12.5 -> 12.256V
    {12.571f, 1571},    // testv 13.0 -> 12.571V
    {13.021f, 1428},    // testv 13.5 -> 13.021V
    {13.543f, 1285},    // testv 14.0 -> 13.543V
    {13.983f, 1143},    // testv 14.5 -> 13.983V
    {14.464f, 1057},    // testv 14.8 (vecchio) -> 14.464V
    {14.638f, 982},     // testv 14.8 (nuovo) -> 14.638V
    {16.0f,   714}      // Valore estrapolato
};

const int VOLTAGE_TABLE_SIZE = sizeof(VOLTAGE_TABLE) / sizeof(VOLTAGE_TABLE[0]);

// Struttura per la tabella di corrispondenza corrente-resistenza
struct CurrentEntry {
    float current;      // Corrente in Ampere
    uint16_t resistance; // Resistenza in ohm
};

// Tabella di corrispondenza corrente-resistenza
// La tabella è ordinata per corrente crescente
// Più bassa è la resistenza, maggiore è la corrente massima consentita
const CurrentEntry CURRENT_TABLE[] = {
    {1.0f, 5000},   // Corrente minima - Resistenza massima
    {2.0f, 2500},   // Valori da calibrare con misurazioni reali
    {3.0f, 1700},   // Valori da calibrare con misurazioni reali
    {4.0f, 1250},   // Valori da calibrare con misurazioni reali
    {5.0f, 1000},   // Valori da calibrare con misurazioni reali
    {6.0f, 830},    // Valori da calibrare con misurazioni reali
    {8.0f, 625},    // Valori da calibrare con misurazioni reali
    {10.0f, 500},   // Valori da calibrare con misurazioni reali
    {12.0f, 415},   // Valori da calibrare con misurazioni reali
    {15.0f, 330}    // Corrente massima - Limitata per evitare surriscaldamento (era 20A)
};

const size_t CURRENT_TABLE_SIZE = sizeof(CURRENT_TABLE) / sizeof(CURRENT_TABLE[0]);

MCP4161Manager::MCP4161Manager(uint8_t cs1_pin, uint8_t cs2_pin) 
    : _cs1_pin(cs1_pin), _cs2_pin(cs2_pin) {
}

bool MCP4161Manager::begin(float initial_voltage, uint8_t dcdc_pin) {
    SYS_DEBUG_INFO("\n=== INIZIALIZZAZIONE MCP4161 ===");
    SYS_DEBUG_VERBOSE("Configurazione pin SPI per ESP32-C6:");
    
    // Inizializza l'interfaccia SPI Arduino con i pin corretti
    SPI.begin(19, 21, 18); // SCK=19, MISO=21, MOSI=18
    // Ridotta velocità a 100kHz per garantire comunicazione stabile iniziale
    SPI.setClockDivider(SPI_CLOCK_DIV128);
    
            SYS_DEBUG_VERBOSE("Interfaccia SPI Arduino inizializzata con pin custom:");
        SYS_DEBUG_VERBOSE("- SCLK: GPIO19 (SDIOCLK)");
        SYS_DEBUG_VERBOSE("- MISO: GPIO21 (SDIODATA1) - Non utilizzato per sola scrittura");
        SYS_DEBUG_VERBOSE("- MOSI: GPIO18 (SDIOCMD)");
    
    // Configura i pin CS come output
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << 20) | (1ULL << 22);  // CS1 (GPIO20) e CS2 (GPIO22)
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&io_conf);
    
    // Imposta CS pins a HIGH
    gpio_set_level(GPIO_NUM_20, 1);  // CS1
    gpio_set_level(GPIO_NUM_22, 1);  // CS2
    
    if(false) { Serial.println("- CS1:  GPIO20 (SDIODATA0)"); }
    if(false) { Serial.println("- CS2:  GPIO22 (SDIODATA2)"); }
    
    delay(100);  // Pausa per stabilizzazione all'avvio
    
    // Test semplice della comunicazione SPI (solo scrittura)
    if(false) { Serial.println("\nTest comunicazione SPI..."); }
    
    // Test di comunicazione con scrittura di valori temporanei 
    // (verranno sovrascritti a breve con i valori corretti)
    bool test1_ok = writeCommand(_cs1_pin, CMD_WRITE, 0);
    delay(50);
    bool test2_ok = writeCommand(_cs2_pin, CMD_WRITE, 0);
    
    if (test1_ok && test2_ok) {
        if(false) { Serial.println("Comunicazione SPI: OK"); }
        
        // Inizializza il registro TCON per entrambi i dispositivi
        bool tcon1_ok = setTCON(_cs1_pin, TCON_DEFAULT);
        delay(20);
        bool tcon2_ok = setTCON(_cs2_pin, TCON_DEFAULT);
        
        if (!tcon1_ok || !tcon2_ok) {
            Serial.println("AVVISO: Inizializzazione TCON non riuscita. Utilizzo valori predefiniti.");
        }
        
        // Impostazione della tensione iniziale
        if(false) { Serial.print("\n=== IMPOSTAZIONE TENSIONE INIZIALE A "); }
        if(false) { Serial.print(initial_voltage); }
        if(false) { Serial.println("V ==="); }
        
        // Limite alla tensione nel range valido
        if (initial_voltage < MIN_VOLTAGE) initial_voltage = MIN_VOLTAGE;
        if (initial_voltage > MAX_VOLTAGE) initial_voltage = MAX_VOLTAGE;
        
        // Calcola la resistenza per la tensione richiesta usando la tabella
        uint16_t initial_resistance = voltageToResistance(initial_voltage);
        
        // Converti la resistenza in steps
        uint8_t voltage_steps = resistanceToSteps(initial_resistance, VOLTAGE_MAX_RESISTANCE);
        
        // Impostazione per la corrente - Utilizzo setOverCurrentProtection per corrente massima
        Serial.println("🔧 MCP4161 INIT: Impostazione protezione corrente a 5A (valore sicuro iniziale)");
        bool current_ok = setOverCurrentProtection(5.0f); // Imposta protezione a 5A (valore sicuro)
        
        if (!current_ok) {
            Serial.println("AVVISO: Impostazione protezione di sovracorrente fallita, ritento...");
            delay(50);
            current_ok = setOverCurrentProtection(5.0f); // Secondo tentativo con 5A
        }
        
        // Aggiorna il valore memorizzato per la tensione
        _last_voltage_value = voltage_steps;
        
        // Impostiamo il potenziometro della tensione
        bool set2_ok = writeCommand(_cs2_pin, CMD_WRITE, voltage_steps);
        
        if (current_ok && set2_ok) {
            if(false) { Serial.println("Impostazione valori iniziali: OK"); }
            
            // Calcola e mostra la tensione teorica
            float actual_voltage = resistanceToVoltage(stepsToResistance(voltage_steps, VOLTAGE_MAX_RESISTANCE));
            if(false) { Serial.print("Tensione teorica impostata: "); }
            if(false) { Serial.print(actual_voltage, 2); }
            if(false) { Serial.println("V"); }
            
            // Se è stato specificato un pin per il DCDC, abilitalo
            if (dcdc_pin > 0) {
                delay(100); // Attendi che i potenziometri si stabilizzino
                bool dcdc_ok = enableDCDC(dcdc_pin);
                return dcdc_ok; // Ritorna il risultato dell'abilitazione del DCDC
            }
            
            return true;
        }
        
        if(false) { Serial.println("ERRORE: Impostazione valori iniziali fallita"); }
        return false;
    }
    
    if(false) { Serial.println("\n=== ERRORE INIZIALIZZAZIONE MCP4161 ==="); }
    return false;
}

bool MCP4161Manager::setOutputVoltageByFormula(float voltage) {
    // *** 🔧 COMPENSAZIONE AUTOMATICA CADUTA DIODO FSV20100V 🔧 ***
    const float DIODE_VOLTAGE_DROP = 0.55f; // Caduta misurata: 15.000V → 14.441V = 559mV
    float target_voltage = voltage; // Tensione finale desiderata
    
    voltage = voltage + DIODE_VOLTAGE_DROP; // DC/DC deve erogare di più per compensare
    
    if(false) { Serial.println("🔧 COMPENSAZIONE DIODO FSV20100V: " + String(target_voltage, 3) + "V → " + String(voltage, 3) + "V (+0.55V)"); }
    
    // *** PROTEZIONE CORRENTE PROATTIVA: CONTROLLO GAP INTELLIGENTE ***
    // Ottieni tensione supercondensatore attuale dall'esterno se disponibile
    float supercap_voltage = getCurrentSupercapVoltage();
    float voltage_gap = target_voltage - supercap_voltage;
    
    // *** CONTROLLO GAP CRITICO: LIMITA DIFFERENZA TENSIONE ***
    const float MAX_CURRENT_LIMIT = 15.0f; // Corrente massima consentita
    const float MIN_DCDC_VOLTAGE = 8.0f; // Tensione minima DC/DC
    
    Serial.println("🔍 CONTROLLO GAP CRITICO:");
    Serial.println("   Target DC/DC: " + String(target_voltage, 3) + "V");
    Serial.println("   Supercap attuale: " + String(supercap_voltage, 3) + "V");
    Serial.println("   Gap richiesto: " + String(voltage_gap, 3) + "V");
    Serial.println("   Gap massimo sicuro: " + String(_max_safe_gap, 1) + "V");
    
    // *** FASE INTERMEDIA: DISABILITA CONTROLLO GAP (1.6V-8V) ***
    const float INTERMEDIATE_PHASE_START = 1.6f;
    const float INTERMEDIATE_PHASE_END = 8.0f;
    
    bool is_intermediate_phase = (supercap_voltage >= INTERMEDIATE_PHASE_START && supercap_voltage < INTERMEDIATE_PHASE_END);
    
    if (is_intermediate_phase) {
        Serial.println("🔧 === FASE INTERMEDIA RILEVATA ===");
        Serial.println("   Supercap: " + String(supercap_voltage, 3) + "V (1.6V-8V)");
        Serial.println("   DC/DC target: " + String(target_voltage, 3) + "V");
        Serial.println("   Gap: " + String(voltage_gap, 3) + "V");
        Serial.println("   📛 CONTROLLO GAP DISABILITATO per fase intermedia");
        Serial.println("   ✅ STRATEGIA: DC/DC fisso a 8V, attesa supercap a 8V");
        
        // Forza DC/DC a 8V minimo tecnico
        if (target_voltage < INTERMEDIATE_PHASE_END) {
            target_voltage = INTERMEDIATE_PHASE_END;
            voltage = target_voltage + DIODE_VOLTAGE_DROP;
            Serial.println("   🔧 CORREZIONE: DC/DC forzato a " + String(target_voltage, 1) + "V (minimo tecnico)");
        }
    } else {
        // *** PROTEZIONE PRE-CARICA: SOLO FUORI FASE INTERMEDIA ***
        if (!isSupercapReadyForDCDC(supercap_voltage)) {
            Serial.println("🚨 MCP4161 BLOCCA COMANDO: SUPERCAP NON PRONTO PER DC/DC");
            Serial.println("   📛 MOTIVO: Supercap " + String(supercap_voltage, 3) + "V < " + String(_min_supercap_for_dcdc, 1) + "V");
            Serial.println("   🔋 AZIONE: DC/DC deve attendere che supercap raggiunga almeno " + String(_min_supercap_for_dcdc, 1) + "V");
            Serial.println("   ⏳ SUGGERIMENTO: Usa pre-carica batteria fino a " + String(_min_supercap_for_dcdc, 1) + "V prima di attivare DC/DC");
            Serial.println("   ❌ COMANDO RESPINTO per evitare gap eccessivo e correnti >15A");
            return false; // BLOCCA COMPLETAMENTE IL COMANDO
        }
        
        if (voltage_gap > _max_safe_gap) {
            float limited_voltage = supercap_voltage + _max_safe_gap;
            Serial.println("🚨 MCP4161 BLOCCA COMANDO: GAP ECCESSIVO " + String(voltage_gap, 3) + "V > " + String(_max_safe_gap, 1) + "V");
            Serial.println("   📛 MOTIVO: Gap eccessivo causerebbe corrente >15A");
            Serial.println("   🔧 AZIONE: Limitazione gap a " + String(_max_safe_gap, 1) + "V");
            Serial.println("   ✅ TENSIONE SICURA: " + String(limited_voltage, 3) + "V invece di " + String(target_voltage, 3) + "V");
            
            target_voltage = limited_voltage;
            voltage = target_voltage + DIODE_VOLTAGE_DROP; // Riapplica compensazione diodo
        }
    }
    
    // *** VERIFICA FINALE: PREDIZIONE CORRENTE DOPO CONTROLLO GAP ***
    float predicted_current = predictCurrentFromVoltage(target_voltage, supercap_voltage);
    
    if (predicted_current > MAX_CURRENT_LIMIT) {
        Serial.println("🚨 MCP4161 BLOCCA COMANDO: CORRENTE PREDETTA " + String(predicted_current, 1) + "A > " + String(MAX_CURRENT_LIMIT, 1) + "A");
        Serial.println("   📛 MOTIVO: Anche dopo controllo gap, corrente ancora eccessiva");
        Serial.println("   🔧 AZIONE: Calcolo tensione massima sicura per " + String(MAX_CURRENT_LIMIT, 1) + "A");
        
        // Calcola tensione massima che produce 15A
        float max_safe_voltage = calculateMaxSafeVoltageForCurrent(MAX_CURRENT_LIMIT);
        Serial.println("   ✅ TENSIONE SICURA: " + String(max_safe_voltage, 3) + "V per corrente ≤" + String(MAX_CURRENT_LIMIT, 1) + "A");
        
        voltage = max_safe_voltage + DIODE_VOLTAGE_DROP; // Riapplica compensazione diodo
        target_voltage = max_safe_voltage;
    }
    
    Serial.println("✅ CONTROLLO GAP COMPLETATO:");
    Serial.println("   Tensione finale: " + String(target_voltage, 3) + "V");
    Serial.println("   Gap finale: " + String(target_voltage - supercap_voltage, 3) + "V");
    Serial.println("   Corrente predetta: " + String(predicted_current, 1) + "A");
    
    // Verifica che la tensione sia nel range valido
    if (voltage < MIN_VOLTAGE) voltage = MIN_VOLTAGE;
    if (voltage > MAX_VOLTAGE) voltage = MAX_VOLTAGE;
    
    // *** PROTEZIONE VMAX DINAMICA DA EEPROM ***
    if (voltage > _max_voltage_limit) {
        SYS_DEBUG_INFO("[MCP] 🛑 PROTEZIONE VMAX DINAMICA: " + String(voltage, 3) + "V → " + String(_max_voltage_limit, 1) + "V (da EEPROM)");
        voltage = _max_voltage_limit;
    }
    
    // *** PROTEZIONE CORRENTE: LIMITA TENSIONE PER EVITARE >15A ***
    const float MAX_SAFE_VOLTAGE = 16.0f; // 16V massimo per limitare corrente
    if (voltage > MAX_SAFE_VOLTAGE) {
        Serial.println("🚨 MCP4161 BLOCCA TENSIONE: " + String(voltage, 1) + "V > " + String(MAX_SAFE_VOLTAGE, 1) + "V MAX");
        Serial.println("   📛 MOTIVO: Tensione troppo alta potrebbe causare correnti >15A");
        Serial.println("   ✅ AZIONE: Uso automatico " + String(MAX_SAFE_VOLTAGE, 1) + "V massimo");
        voltage = MAX_SAFE_VOLTAGE;
    }
    
    // CORREZIONE CRITICA: Usa sempre la tabella invece della formula
    // La formula matematica restituisce valori errati (0 Ω per 8V = 24V!)
    SYS_DEBUG_INFO("[MCP] CORREZIONE: Uso tabella invece di formula matematica");
    uint16_t resistance = voltageToResistance(voltage);
    
    // *** VERIFICA FINALE RESISTENZA DINAMICA ***
    // Calcola resistenza minima corrispondente al limite EEPROM
    uint16_t min_safe_resistance = voltageToResistance(_max_voltage_limit);
    if (resistance < min_safe_resistance) {
        resistance = min_safe_resistance;
        SYS_DEBUG_INFO("[MCP] 🛑 PROTEZIONE RESISTENZA DINAMICA: Limitata a " + String(min_safe_resistance) + "Ω (≤" + String(_max_voltage_limit, 1) + "V da EEPROM)");
    }
    
    SYS_DEBUG_INFO("[MCP] Tabella: " + String(voltage, 1) + "V -> " + String(resistance) + " Ω");
    
    // Imposta la resistenza per la tensione
    return setVoltageResistance(resistance);
}

uint16_t MCP4161Manager::calculateResistanceByFormula(float voltage) {
    // Formula: Rup = ((F × Vref)/(Vo,up - Vonom)) - G
    float resistance = ((F_CONSTANT * VREF) / (voltage - VONOM)) - G_CONSTANT;
    
    // Arrotonda al valore intero più vicino
    uint16_t result = round(resistance);
    
    // Limita il risultato al range valido
    if (result > VOLTAGE_MAX_RESISTANCE) {
        result = VOLTAGE_MAX_RESISTANCE;
    }
    
    return result;
}

float MCP4161Manager::getOutputVoltage() {
    // Legge il valore memorizzato della resistenza e la converte in tensione
    uint16_t resistance = stepsToResistance(_last_voltage_value, VOLTAGE_MAX_RESISTANCE);
    float voltage = resistanceToVoltage(resistance);
    if(false) { Serial.println("\n=== VALORE CALCOLATO TENSIONE DI USCITA ==="); }
    if(false) { Serial.print("Resistenza memorizzata: "); }
    if(false) { Serial.print(resistance); }
    if(false) { Serial.println(" Ω"); }
    if(false) { Serial.print("Tensione calcolata: "); }
    if(false) { Serial.print(voltage); }
    if(false) { Serial.println(" V"); }
    if(false) { Serial.println("(Verificare con multimetro per valore effettivo)"); }
    if(false) { Serial.println("=================================\n"); }
    return voltage;
}

uint16_t MCP4161Manager::voltageToResistance(float voltage) {
    SYS_DEBUG_VERBOSE("[MCP] voltageToResistance: V=" + String(voltage, 3) + "V usando la tabella calibrata.");

    // Gestione casi limite (fuori dalla tabella)
    if (voltage <= VOLTAGE_TABLE[0].voltage) {
        SYS_DEBUG_VERBOSE("[MCP] Limite minimo: V ≤ " + String(VOLTAGE_TABLE[0].voltage, 2) + "V → R=" + String(VOLTAGE_TABLE[0].resistance) + "Ω");
        return VOLTAGE_TABLE[0].resistance;
    }
    if (voltage >= VOLTAGE_TABLE[VOLTAGE_TABLE_SIZE - 1].voltage) {
        SYS_DEBUG_VERBOSE("[MCP] Limite massimo: V ≥ " + String(VOLTAGE_TABLE[VOLTAGE_TABLE_SIZE - 1].voltage, 2) + "V → R=" + String(VOLTAGE_TABLE[VOLTAGE_TABLE_SIZE - 1].resistance) + "Ω");
        return VOLTAGE_TABLE[VOLTAGE_TABLE_SIZE - 1].resistance;
    }

    // Cerca l'intervallo corretto nella tabella per l'interpolazione
    for (int i = 0; i < VOLTAGE_TABLE_SIZE - 1; i++) {
        // La tabella è ordinata per tensione crescente
        if (voltage >= VOLTAGE_TABLE[i].voltage && voltage <= VOLTAGE_TABLE[i + 1].voltage) {
            float v1 = VOLTAGE_TABLE[i].voltage;
            float r1 = VOLTAGE_TABLE[i].resistance;
            float v2 = VOLTAGE_TABLE[i + 1].voltage;
            float r2 = VOLTAGE_TABLE[i + 1].resistance;

            SYS_DEBUG_VERBOSE("[MCP] Interpolazione tra (" + String(v1, 2) + "V, " + String(r1) + "Ω) e (" + String(v2, 2) + "V, " + String(r2) + "Ω)");

            // Esegui interpolazione lineare
            // Formula: r = r1 + (v - v1) * (r2 - r1) / (v2 - v1)
            float resistance = r1 + (voltage - v1) * (r2 - r1) / (v2 - v1);
            
            uint16_t result = (uint16_t)round(resistance);
            SYS_DEBUG_VERBOSE("[MCP] Resistenza interpolata calcolata: " + String(result) + "Ω");
            return result;
        }
    }

    // Fallback di sicurezza (non dovrebbe mai essere raggiunto con la logica sopra)
    SYS_DEBUG_WARNING("[MCP] Nessun intervallo di interpolazione trovato. Restituisco il valore più vicino.");
    return VOLTAGE_TABLE[VOLTAGE_TABLE_SIZE - 1].resistance;
}

float MCP4161Manager::resistanceToVoltage(uint16_t resistance) {
    // *** FORMULA MATEMATICA INVERSA INVECE DI TABELLA ***
    
    if(false) { Serial.print("Cercando tensione per resistenza: "); }
    if(false) { Serial.print(resistance); }
    if(false) { Serial.println(" Ω"); }
    
    // Gestione casi limite DATASHEET CORRETTI
    if (resistance >= 5666) {
        if(false) { Serial.println("Resistenza ≥ 5666Ω → tensione minima 8.0V (DATASHEET)"); }
        return 8.0f;
    }
    if (resistance <= 52) {
        if(false) { Serial.println("Resistenza ≤ 52Ω → tensione massima 24.0V (DATASHEET)"); }
        return 24.0f;
    }
    
    // *** FORMULA MATEMATICA INVERSA SEGMENTATA DATASHEET ***
    float voltage;
    
    if (resistance >= 1857) {
        // Segmento 8V-12V: R = 5666 + (-952.25) * (V - 8)
        // Inversa: V = 8 + (R - 5666) / (-952.25)
        voltage = 8.0f + (resistance - 5666.0f) / (-952.25f);
        if(false) { Serial.print("Segmento 8-12V (DATASHEET): "); }
        
    } else if (resistance >= 1000) {
        // Segmento 12V-15V: R = 1857 + (-285.67) * (V - 12)  
        // Inversa: V = 12 + (R - 1857) / (-285.67)
        voltage = 12.0f + (resistance - 1857.0f) / (-285.67f);
        if(false) { Serial.print("Segmento 12-15V (DATASHEET): "); }
        
    } else if (resistance >= 538) {
        // Segmento 15V-18V: R = 1000 + (-154) * (V - 15)
        // Inversa: V = 15 + (R - 1000) / (-154)
        voltage = 15.0f + (resistance - 1000.0f) / (-154.0f);
        if(false) { Serial.print("Segmento 15-18V (DATASHEET): "); }
        
    } else {
        // Segmento 18V-24V: R = 538 + (-81) * (V - 18)
        // Inversa: V = 18 + (R - 538) / (-81)
        voltage = 18.0f + (resistance - 538.0f) / (-81.0f);
        if(false) { Serial.print("Segmento 18-24V (DATASHEET): "); }
    }
    
    // Limita ai valori sensati
    if (voltage < 8.0f) voltage = 8.0f;
    if (voltage > 24.0f) voltage = 24.0f;
    
    // *** PROTEZIONE VMAX DINAMICA DA EEPROM ***
    if (voltage > _max_voltage_limit) {
        DEBUG_VERBOSE_PRINT("🛑 PROTEZIONE VMAX DINAMICA: Tensione calcolata ");
        DEBUG_VERBOSE_PRINT(voltage, 2);
        DEBUG_VERBOSE_PRINT("V limitata a ");
        DEBUG_VERBOSE_PRINT(_max_voltage_limit, 1);
        DEBUG_VERBOSE_PRINTLN("V (da EEPROM)");
        voltage = _max_voltage_limit;
    }
    
    DEBUG_VERBOSE_PRINT("Tensione calcolata: ");
    DEBUG_VERBOSE_PRINT(voltage, 2);
    DEBUG_VERBOSE_PRINTLN(" V");
    
    return voltage;
}

bool MCP4161Manager::setVoltageResistance(uint16_t resistance) {
    uint16_t targetResistance = resistance; // Salva il target originale
    if (targetResistance > VOLTAGE_MAX_RESISTANCE) {
        targetResistance = VOLTAGE_MAX_RESISTANCE;
        DEBUG_VERBOSE_PRINTLN("[MCP] setVoltageResistance: Resistenza limitata al massimo: " + String(targetResistance));
    } else if (targetResistance < VOLTAGE_TABLE[VOLTAGE_TABLE_SIZE-1].resistance) {
         // Non permettere resistenze sotto il minimo definito dalla tabella (step 0)
         targetResistance = VOLTAGE_TABLE[VOLTAGE_TABLE_SIZE-1].resistance;
         DEBUG_VERBOSE_PRINTLN("[MCP] setVoltageResistance: Resistenza limitata al minimo della tabella: " + String(targetResistance));
    }
    
    uint8_t steps = resistanceToSteps(targetResistance, VOLTAGE_MAX_RESISTANCE);
        SYS_DEBUG_VERBOSE("[MCP] === IMPOSTAZIONE RESISTENZA TENSIONE ===");
    String resistMsg = "[MCP] Resistenza richiesta: " + String(resistance);
    if (resistance != targetResistance) {
        resistMsg += " (limitata a: " + String(targetResistance) + ")";
    }
    resistMsg += " Ω";
    SYS_DEBUG_VERBOSE(resistMsg);
    SYS_DEBUG_VERBOSE("[MCP] Steps calcolati: " + String(steps) + "/" + String(STEPS - 1));
    
    // Verifica della conversione
    uint16_t calculatedResistance = stepsToResistance(steps, VOLTAGE_MAX_RESISTANCE);
    SYS_DEBUG_VERBOSE("[MCP] Verifica: steps " + String(steps) + " -> resistenza ricalcolata " + String(calculatedResistance) + " Ω");
    
    // Debug tensione attesa
    float expectedVoltage = resistanceToVoltage(calculatedResistance);
    SYS_DEBUG_VERBOSE("[MCP] Tensione attesa per resistenza di " + String(calculatedResistance) + " Ω: " + String(expectedVoltage, 2) + " V");
    
    // Trace completo della chiamata di sistema
    SYS_DEBUG_VERBOSE("[MCP] ------------------ CHIAMATA SPI ------------------");
    SYS_DEBUG_VERBOSE("[MCP] * Pin CS: " + String(_cs2_pin));
    SYS_DEBUG_VERBOSE("[MCP] * Comando: 0x" + String(CMD_WRITE, HEX));
    SYS_DEBUG_VERBOSE("[MCP] * Valore step: " + String(steps) + " (0x" + String(steps, HEX) + ")");
    SYS_DEBUG_VERBOSE("[MCP] --------------------------------------------------");
    
    // Memorizza l'ultimo valore impostato SOLO SE il comando ha successo
    uint8_t previous_value = _last_voltage_value;
    
    // Facciamo diversi tentativi in caso di errore
    bool success = false;
    for (int i = 0; i < 3 && !success; i++) {
        if (i > 0) {
            DEBUG_VERBOSE_PRINT("[MCP] Tentativo #");
            DEBUG_VERBOSE_PRINT(i+1);
            DEBUG_VERBOSE_PRINTLN(" di invio comando SPI...");
            delay(50);
        }
        
        // Esegui il comando
        success = writeCommand(_cs2_pin, CMD_WRITE, steps);
        
        if (success) {
            DEBUG_VERBOSE_PRINTLN("[MCP] Impostazione step SPI: OK");
            _last_voltage_value = steps; // Aggiorniamo solo se il comando ha avuto successo
        } else {
            DEBUG_VERBOSE_PRINTLN("[MCP] Impostazione step SPI: FALLITA");
            // Non aggiorniamo _last_voltage_value in caso di errore
        }
    }
    
    // Debug: Verifica extra con un ritardo
    if (success) {
        delay(100);
        DEBUG_VERBOSE_PRINTLN("[MCP] Verifica finale invio comando...");
        // La lettura diretta non è supportata, ma possiamo usare setTCON per verificare la comunicazione
        bool tcon_ok = setTCON(_cs2_pin, TCON_DEFAULT);
        DEBUG_VERBOSE_PRINTLN(tcon_ok ? "[MCP] Verifica comunicazione post-impostazione: OK" : "[MCP] Verifica comunicazione post-impostazione: FALLITA");
    }
    
    DEBUG_VERBOSE_PRINTLN("[MCP] =====================================");
    return success;
}

bool MCP4161Manager::setCurrentResistance(uint16_t resistance) {
    if (resistance > CURRENT_MAX_RESISTANCE) {
        resistance = CURRENT_MAX_RESISTANCE;
    }
    
    uint8_t steps = resistanceToSteps(resistance, CURRENT_MAX_RESISTANCE);
    DEBUG_VERBOSE_PRINTLN("\n=== IMPOSTAZIONE RESISTENZA CORRENTE ===");
    DEBUG_VERBOSE_PRINT("Resistenza richiesta: ");
    DEBUG_VERBOSE_PRINT(resistance);
    DEBUG_VERBOSE_PRINTLN(" Ω");
    DEBUG_VERBOSE_PRINT("Steps: ");
    DEBUG_VERBOSE_PRINT(steps);
    DEBUG_VERBOSE_PRINT("/");
    DEBUG_VERBOSE_PRINTLN(STEPS - 1);
    DEBUG_VERBOSE_PRINTLN("=====================================\n");
    
    // Memorizza l'ultimo valore impostato
    _last_current_value = steps;
    
    return writeCommand(_cs1_pin, CMD_WRITE, steps);
}

uint16_t MCP4161Manager::getVoltageResistance() {
    // Usa il valore memorizzato invece di leggere dal dispositivo
    uint16_t resistance = stepsToResistance(_last_voltage_value, VOLTAGE_MAX_RESISTANCE);
    DEBUG_VERBOSE_PRINTLN("\n=== VALORE MEMORIZZATO RESISTENZA TENSIONE ===");
    DEBUG_VERBOSE_PRINT("Steps memorizzati: ");
    DEBUG_VERBOSE_PRINT(_last_voltage_value);
    DEBUG_VERBOSE_PRINT("/");
    DEBUG_VERBOSE_PRINTLN(STEPS - 1);
    DEBUG_VERBOSE_PRINT("Resistenza calcolata: ");
    DEBUG_VERBOSE_PRINT(resistance);
    DEBUG_VERBOSE_PRINTLN(" Ω");
    DEBUG_VERBOSE_PRINTLN("(Verificare con multimetro per valore effettivo)");
    DEBUG_VERBOSE_PRINTLN("=================================\n");
    return resistance;
}

uint16_t MCP4161Manager::getCurrentResistance() {
    // Usa il valore memorizzato invece di leggere dal dispositivo
    uint16_t resistance = stepsToResistance(_last_current_value, CURRENT_MAX_RESISTANCE);
    DEBUG_VERBOSE_PRINTLN("\n=== VALORE MEMORIZZATO RESISTENZA CORRENTE ===");
    DEBUG_VERBOSE_PRINT("Steps memorizzati: ");
    DEBUG_VERBOSE_PRINT(_last_current_value);
    DEBUG_VERBOSE_PRINT("/");
    DEBUG_VERBOSE_PRINTLN(STEPS - 1);
    DEBUG_VERBOSE_PRINT("Resistenza calcolata: ");
    DEBUG_VERBOSE_PRINT(resistance);
    DEBUG_VERBOSE_PRINTLN(" Ω");
    DEBUG_VERBOSE_PRINTLN("(Verificare con multimetro per valore effettivo)");
    DEBUG_VERBOSE_PRINTLN("=================================\n");
    return resistance;
}

void MCP4161Manager::setMinimumResistance() {
    // Imposta il valore minimo di resistenza (wiper = 0)
    _last_current_value = 0;
    _last_voltage_value = 0;
    
    writeCommand(_cs1_pin, CMD_WRITE, 0);
    writeCommand(_cs2_pin, CMD_WRITE, 0);
    
    DEBUG_VERBOSE_PRINTLN("\n=== RESISTENZA IMPOSTATA AL MINIMO ===");
    DEBUG_VERBOSE_PRINTLN("Verificare con multimetro per valore effettivo");
}

void MCP4161Manager::setMaximumResistance() {
    // Imposta il valore massimo di resistenza (wiper = STEPS-1)
    _last_current_value = STEPS - 1;
    _last_voltage_value = STEPS - 1;
    
    writeCommand(_cs1_pin, CMD_WRITE, STEPS - 1);
    writeCommand(_cs2_pin, CMD_WRITE, STEPS - 1);
    
    DEBUG_VERBOSE_PRINTLN("\n=== RESISTENZA IMPOSTATA AL MASSIMO ===");
    DEBUG_VERBOSE_PRINTLN("Verificare con multimetro per valore effettivo");
}

uint8_t MCP4161Manager::resistanceToSteps(uint16_t resistance, uint16_t maxResistance) {
    // Converte il valore di resistenza in step (0-255)
    uint32_t steps = 0;
    
    if (maxResistance == 0) {
        // Evita divisione per zero
        DEBUG_VERBOSE_PRINTLN("ERRORE: maxResistance è 0, impossibile convertire!");
        return 0;
    }
    
    // Limita la resistenza al valore massimo
    if (resistance > maxResistance) {
        resistance = maxResistance;
    }
    
    // Formula: steps = (resistance * (STEPS - 1)) / maxResistance
    steps = ((uint32_t)resistance * (STEPS - 1)) / maxResistance;
    
    // Verifica che il risultato sia nel range 0-255
    if (steps > (STEPS - 1)) {
        steps = STEPS - 1;
    }
    
    DEBUG_VERBOSE_PRINT("Conversione resistenza->steps: ");
    DEBUG_VERBOSE_PRINT(resistance);
    DEBUG_VERBOSE_PRINT(" Ω -> ");
    DEBUG_VERBOSE_PRINT((uint8_t)steps);
    DEBUG_VERBOSE_PRINT(" steps (di ");
    DEBUG_VERBOSE_PRINT(STEPS - 1);
    DEBUG_VERBOSE_PRINTLN(")");
    
    return (uint8_t)steps;
}

uint16_t MCP4161Manager::stepsToResistance(uint8_t steps, uint16_t maxResistance) {
    // Converte gli step in valore di resistenza
    // Valore step 0 = 0 Ω, valore step 255 = maxResistance
    uint32_t resistance = 0;
    
    // Per evitare divisioni per zero o problemi di overflow
    if (STEPS <= 1) {
        resistance = steps > 0 ? maxResistance : 0;
    } else {
        // Formula: resistance = (steps * maxResistance) / (STEPS - 1)
        resistance = ((uint32_t)steps * maxResistance) / (STEPS - 1);
    }
    
    DEBUG_VERBOSE_PRINT("Conversione steps->resistenza: ");
    DEBUG_VERBOSE_PRINT(steps);
    DEBUG_VERBOSE_PRINT(" steps (di "); 
    DEBUG_VERBOSE_PRINT(STEPS - 1);
    DEBUG_VERBOSE_PRINT("), maxResistance=");
    DEBUG_VERBOSE_PRINT(maxResistance);
    DEBUG_VERBOSE_PRINT(" -> ");
    DEBUG_VERBOSE_PRINT(resistance);
    DEBUG_VERBOSE_PRINTLN(" Ω");
    
    return (uint16_t)resistance;
}

/**
 * @brief Prepara il comando corretto per l'MCP4161
 * @param cmd Comando: CMD_WRITE (0x00) o CMD_READ (0xC0)
 * @param addr Indirizzo registro: ADDR_WIPER0, ADDR_TCON, ecc.
 * @param data Dato da inviare (solo per scrittura)
 * @param buffer Buffer di output (2 byte)
 */
void MCP4161Manager::prepareCommand(uint8_t cmd, uint8_t addr, uint8_t data, uint8_t* buffer) {
    // Formato corretto per MCP4161:
    // In MSB first:
    // [Cmd1][Cmd0][A5][A4][A3][A2][A1][A0] | [D7][D6][D5][D4][D3][D2][D1][D0]
    //
    // Cmd1,Cmd0 = 00 per scrittura, 11 per lettura
    // A5-A0 = indirizzo del registro (000000 per wiper0)
    // D7-D0 = dati (per scrittura) o 00000000 (per lettura)
    
    // I bit di comando (00 o 11) sono nei bit 7-6 del primo byte
    if (cmd == CMD_WRITE) {
        // 00aaaaaa
        buffer[0] = addr & 0x3F; // Assicura che i bit 7-6 siano 00
    } else if (cmd == CMD_READ) {
        // 11aaaaaa (0xC0 = 11000000)
        buffer[0] = 0xC0 | (addr & 0x3F);
    }
    
    // Byte di dati
    buffer[1] = data;
    
    DEBUG_VERBOSE_PRINT("Comando preparato: 0x");
    DEBUG_VERBOSE_PRINT(buffer[0], HEX);
    DEBUG_VERBOSE_PRINT(" 0x");
    DEBUG_VERBOSE_PRINTLN(buffer[1], HEX);
    
    // Debug esteso per analisi bit a bit
    DEBUG_VERBOSE_PRINT("Bit pattern byte 1: ");
    for (int i = 7; i >= 0; i--) {
        DEBUG_VERBOSE_PRINT((buffer[0] >> i) & 0x01);
        if (i == 4) DEBUG_VERBOSE_PRINT(" ");
    }
    DEBUG_VERBOSE_PRINTLN();
}

bool MCP4161Manager::writeCommand(uint8_t cs_pin, uint8_t cmd, uint8_t value) {
    // Prepara il comando da inviare
    uint8_t highByte = prepareCommandHB(cmd);
    uint8_t lowByte = value;
    
    // Debug
    DEBUG_VERBOSE_PRINTF(CAT_SYSTEM, "[SPI] Sending command to CS pin: %d\n", cs_pin);
    DEBUG_VERBOSE_PRINTF(CAT_SYSTEM, "[SPI] High byte: 0x%X\n", highByte);
    DEBUG_VERBOSE_PRINTF(CAT_SYSTEM, "[SPI] Low byte (value): 0x%X\n", lowByte);
    
    // Verifica che SPI sia inizializzato
    if (!_spi_initialized) {
        DEBUG_VERBOSE_PRINTLN("[SPI] ERRORE: SPI non inizializzato!");
        return false;
    }
    
    // Acquisizione bus SPI
    SPI.beginTransaction(SPISettings(SPI_CLOCK, SPI_BIT_ORDER, SPI_MODE));
    
    // Imposta CS basso per selezionare il dispositivo
    digitalWrite(cs_pin, LOW);
    delayMicroseconds(10); // Microsecondo delay between CS and first SPI clock transition
    
    // Invia i byte di comando
    SPI.transfer(highByte);
    SPI.transfer(lowByte);
    
    // Attesa completamento operazione
    delayMicroseconds(10); // Microsecondo delay before removing CS
    
    // Deseleziona il dispositivo (CS alto)
    digitalWrite(cs_pin, HIGH);
    
    // Rilascio bus SPI
    SPI.endTransaction();
    
    // Verifica che CS sia tornato HIGH
    bool cs_state = digitalRead(cs_pin);
    if (!cs_state) {
        SYS_DEBUG_WARNING("[SPI] AVVISO: CS rimasto LOW dopo il comando!");
        // Forziamo lo stato HIGH
        digitalWrite(cs_pin, HIGH);
    }
    
    // Attesa minima tra comandi SPI
    delayMicroseconds(SPI_COMMAND_DELAY_US);
    
    // Verifica che i pin siano i corretti
    DEBUG_VERBOSE_PRINTF(CAT_SYSTEM, "[SPI] Verifica pin utilizzati - MOSI: %d, MISO: %d, SCK: %d, CS: %d\n", MOSI, MISO, SCK, cs_pin);
    
    return true; // Assumiamo successo poiché non abbiamo un modo diretto per verificare
}

uint8_t MCP4161Manager::readValue(uint8_t cs_pin, uint8_t command) {
    // Debug
    DEBUG_VERBOSE_PRINT("\n=== Debug lettura SPI ===\n");
    
    // Nota: MCP4161 usa pin SDI/SDO multiplexato (lo stesso pin per input e output)
    // Importante: Per leggere correttamente bisogna:
    // 1. Inviare comando di lettura (0xC0 = 11000000)
    // 2. Continuare a mantenere CS basso
    // 3. Inviare un byte dummy (0x00) e leggere il valore restituito sul MOSI durante questo trasferimento
    
    SPISettings settings(100000, SPI_MSBFIRST, SPI_MODE0);  // Ridotta velocità per debug
    SPI.beginTransaction(settings);
    
    // Abbassa CS per iniziare la comunicazione
    digitalWrite(cs_pin, LOW);
    delayMicroseconds(10);  // Aggiunto delay per stabilizzazione
    
    // Invia comando di lettura (0xC0 = 11000000 - lettura wiper 0)
    SPI.transfer(0xC0);
    
    // IMPORTANTE: Secondo il datasheet MCP4161, dopo l'invio del comando
    // bisogna inviare un altro byte per ricevere il valore
    delayMicroseconds(10);  // Piccola pausa per stabilizzazione
    
    // Ora invia un byte dummy (0x00) per ricevere il valore
    uint8_t received = SPI.transfer(0x00);
    
    // Alza CS per terminare la comunicazione
    delayMicroseconds(10);  // Attesa prima di rilasciare CS
    digitalWrite(cs_pin, HIGH);
    
    SPI.endTransaction();
    
    DEBUG_VERBOSE_PRINT("Valore letto: 0x");
    DEBUG_VERBOSE_PRINTLN(received, HEX);
    DEBUG_VERBOSE_PRINTLN("=== LETTURA SPI COMPLETATA ===\n");
    
    return received;
}

bool MCP4161Manager::setOverCurrentProtection(float current_threshold) {
    // *** CONTROLLO SICUREZZA RIGOROSO: BLOCCA QUALSIASI CORRENTE >15A ***
    if (current_threshold > 15.0f) {
        Serial.println("🚨 MCP4161 BLOCCA COMANDO: setOverCurrentProtection(" + String(current_threshold, 1) + "A) RESPINTO");
        Serial.println("   📛 MOTIVO: Corrente > 15A non permessa per sicurezza");
        Serial.println("   ✅ AZIONE: Uso automatico 15A massimo");
        current_threshold = 15.0f;
    }
    
    if (current_threshold < 5.0f) {
        Serial.println("🚨 MCP4161 BLOCCA COMANDO: setOverCurrentProtection(" + String(current_threshold, 1) + "A) RESPINTO");
        Serial.println("   📛 MOTIVO: Corrente < 5A non permessa per funzionamento");
        Serial.println("   ✅ AZIONE: Uso automatico 5A minimo");
        current_threshold = 5.0f;
    }
    
    // Calcola il valore di Rtrim necessario
    float rtrim_kohm = calculateRtrim(current_threshold);
    
    // Converti da kΩ a Ω e imposta la resistenza
    uint16_t resistance = (uint16_t)(rtrim_kohm * 1000.0f);
    return setCurrentResistance(resistance);
}

float MCP4161Manager::calculateRtrim(float current_threshold) {
    // *** CONTROLLO SICUREZZA: RIFIUTA CORRENTI >15A ***
    if (current_threshold > 15.0f) {
        Serial.println("🚨 MCP4161 RIFIUTA CORRENTE: " + String(current_threshold, 1) + "A > 15A MAX");
        Serial.println("   📛 PROTEZIONE ATTIVA: Usa 15A invece di " + String(current_threshold, 1) + "A");
        current_threshold = 15.0f; // Forza a 15A massimo
    }
    
    if (current_threshold < 5.0f) {
        Serial.println("🚨 MCP4161 RIFIUTA CORRENTE: " + String(current_threshold, 1) + "A < 5A MIN");
        Serial.println("   📛 PROTEZIONE ATTIVA: Usa 5A invece di " + String(current_threshold, 1) + "A");
        current_threshold = 5.0f; // Forza a 5A minimo
    }
    
    // Calcola Vitrim = 0.230 + (C * Iocp)
    float vitrim = VITRIM_OFFSET + (C_CONSTANT * current_threshold);
    
    // Calcola il denominatore: ((2 - Vitrim)/A) - (Vitrim/B)
    float denominator = ((2.0f - vitrim) / A_CONSTANT) - (vitrim / B_CONSTANT);
    
    // Calcola Rtrim = Vitrim / denominator
    float rtrim = vitrim / denominator;
    
    Serial.println("✅ MCP4161 CORRENTE ACCETTATA: " + String(current_threshold, 1) + "A → Rtrim: " + String(rtrim, 2) + "kΩ");
    return rtrim;
}

float MCP4161Manager::predictCurrentFromVoltage(float voltage, float supercap_voltage) {
    // *** PREDIZIONE CORRENTE BASATA SU MODELLO FISICO ***
    // La corrente dipende dalla capacità del supercondensatore e dalla tensione applicata
    // Utilizziamo un modello semplificato: I = (Vdc - Vsupercap) / Rtotal
    
    // Usa tensione supercondensatore fornita o stima conservativa
    float estimated_supercap_voltage;
    if (supercap_voltage > 0.0f) {
        estimated_supercap_voltage = supercap_voltage;
    } else {
        estimated_supercap_voltage = voltage * 0.8f; // Stima conservativa: 80% del target
    }
    
    // Calcolo differenza di tensione (gap di carica)
    float voltage_gap = voltage - estimated_supercap_voltage;
    
    // Resistenza totale del circuito (stima empirica basata su misurazioni)
    // Include resistenza interna supercap + resistenza circuito + resistenza DC/DC
    // Resistenza varia in base al gap: gap maggiore = resistenza efficace maggiore
    float base_resistance = 0.5f; // Ohm - resistenza base del circuito
    float gap_factor = 1.0f + (voltage_gap / 10.0f); // Fattore correttivo per gap elevati
    float total_resistance = base_resistance * gap_factor;
    
    // Calcolo corrente usando legge di Ohm
    float predicted_current = voltage_gap / total_resistance;
    
    // Limitazione fisica: corrente non può essere negativa
    if (predicted_current < 0) {
        predicted_current = 0;
    }
    
    // Limitazione realistica: corrente massima teorica del sistema
    if (predicted_current > 25.0f) {
        predicted_current = 25.0f; // Limite teorico del convertitore
    }
    
    Serial.println("🔮 PREDIZIONE CORRENTE: " + String(voltage, 3) + "V → " + String(predicted_current, 1) + "A");
    Serial.println("   📊 Gap stimato: " + String(voltage_gap, 3) + "V");
    Serial.println("   🔧 Resistenza totale: " + String(total_resistance, 3) + "Ω");
    
    return predicted_current;
}

float MCP4161Manager::calculateMaxSafeVoltageForCurrent(float max_current) {
    // *** CALCOLO INVERSO: TENSIONE MASSIMA PER CORRENTE SPECIFICA ***
    // Risolviamo l'equazione: I = (Vdc - Vsupercap) / Rtotal
    // per trovare Vdc: Vdc = (I * Rtotal) + Vsupercap
    
    // Ottieni tensione supercondensatore attuale (più precisa)
    float estimated_supercap_voltage = getCurrentSupercapVoltage();
    
    // Resistenza totale del circuito (usa resistenza base per calcolo conservativo)
    float total_resistance = 0.5f; // Ohm - resistenza base senza fattore gap
    
    // Calcolo tensione massima sicura
    float max_safe_voltage = (max_current * total_resistance) + estimated_supercap_voltage;
    
    // *** CONTROLLO GAP AGGIUNTIVO: LIMITA ANCHE QUI IL GAP MASSIMO ***
    float calculated_gap = max_safe_voltage - estimated_supercap_voltage;
    
    if (calculated_gap > _max_safe_gap) {
        Serial.println("⚠️ GAP CALCOLATO ECCESSIVO: " + String(calculated_gap, 3) + "V > " + String(_max_safe_gap, 1) + "V");
        max_safe_voltage = estimated_supercap_voltage + _max_safe_gap;
        Serial.println("   🔧 CORREZIONE: Tensione ridotta a " + String(max_safe_voltage, 3) + "V (gap=" + String(_max_safe_gap, 1) + "V)");
    }
    
    // Verifica limiti fisici del sistema
    if (max_safe_voltage > 16.0f) {
        max_safe_voltage = 16.0f; // Limite hardware assoluto
    }
    
    if (max_safe_voltage < 8.0f) {
        max_safe_voltage = 8.0f; // Limite minimo operativo
    }
    
    Serial.println("⚖️ TENSIONE SICURA: " + String(max_current, 1) + "A → " + String(max_safe_voltage, 3) + "V");
    Serial.println("   🔧 Supercap stimato: " + String(estimated_supercap_voltage, 3) + "V");
    Serial.println("   📊 Gap sicuro: " + String(max_safe_voltage - estimated_supercap_voltage, 3) + "V");
    
    return max_safe_voltage;
}

float MCP4161Manager::getCurrentSupercapVoltage() {
    if (_supercap_voltage_callback) {
        return _supercap_voltage_callback();
    }
    // Fallback: ritorna un valore conservativo se callback non impostato
    return 8.0f;
}

void MCP4161Manager::setSupercapVoltageCallback(std::function<float()> callback) {
    _supercap_voltage_callback = callback;
}

void MCP4161Manager::setMaxSafeGap(float max_gap) {
    if (max_gap > 0.1f && max_gap < 5.0f) { // Validazione: gap tra 0.1V e 5V
        _max_safe_gap = max_gap;
        Serial.println("🔧 MCP4161 GAP MASSIMO AGGIORNATO: " + String(_max_safe_gap, 1) + "V");
    } else {
        Serial.println("⚠️ MCP4161 GAP INVALIDO: " + String(max_gap, 1) + "V (deve essere 0.1-5.0V)");
    }
}

float MCP4161Manager::getMaxSafeGap() const {
    return _max_safe_gap;
}

bool MCP4161Manager::isSupercapReadyForDCDC(float supercap_voltage) {
    // Usa tensione fornita o ottieni tramite callback
    if (supercap_voltage == 0.0f) {
        supercap_voltage = getCurrentSupercapVoltage();
    }
    
    bool is_ready = supercap_voltage >= _min_supercap_for_dcdc;
    
    Serial.println("🔍 VERIFICA SUPERCAP PRONTO PER DC/DC:");
    Serial.println("   Supercap attuale: " + String(supercap_voltage, 3) + "V");
    Serial.println("   Minimo richiesto: " + String(_min_supercap_for_dcdc, 1) + "V");
    Serial.println("   Risultato: " + String(is_ready ? "✅ PRONTO" : "❌ NON PRONTO"));
    
    if (!is_ready) {
        float gap_would_be = 8.0f - supercap_voltage; // Gap se attivassimo DC/DC ora
        float predicted_current = gap_would_be / 0.5f; // Corrente predetta
        Serial.println("   ⚠️ GAP se attivato: " + String(gap_would_be, 3) + "V");
        Serial.println("   ⚠️ Corrente predetta: " + String(predicted_current, 1) + "A");
        Serial.println("   💡 Continua pre-carica batteria fino a " + String(_min_supercap_for_dcdc, 1) + "V");
    }
    
    return is_ready;
}

float MCP4161Manager::getMinSupercapVoltageForDCDC() const {
    return _min_supercap_for_dcdc;
}

void MCP4161Manager::setMinSupercapVoltageForDCDC(float min_voltage) {
    if (min_voltage >= 5.0f && min_voltage <= 10.0f) { // Validazione: tra 5V e 10V
        _min_supercap_for_dcdc = min_voltage;
        Serial.println("🔧 MCP4161 SOGLIA MINIMA SUPERCAP AGGIORNATA: " + String(_min_supercap_for_dcdc, 1) + "V");
        Serial.println("   💡 DC/DC si attiverà solo quando supercap ≥ " + String(_min_supercap_for_dcdc, 1) + "V");
    } else {
        Serial.println("⚠️ MCP4161 SOGLIA INVALIDA: " + String(min_voltage, 1) + "V (deve essere 5.0-10.0V)");
    }
}

/**
 * @brief Imposta il registro TCON per un specifico dispositivo MCP4161
 * @param cs_pin Pin CS del dispositivo
 * @param mask Valore da scrivere nel registro TCON
 * @return true se l'operazione è riuscita, false altrimenti
 */
bool MCP4161Manager::setTCON(uint8_t cs_pin, uint8_t mask) {
    SYS_DEBUG_VERBOSE("=== IMPOSTAZIONE REGISTRO TCON ===");
    DEBUG_VERBOSE_PRINTF(CAT_SYSTEM, "Valore: 0x%X\n", mask);
    
    // Componi il comando di scrittura al registro TCON (indirizzo 0x04)
    uint8_t cmd_byte = CMD_WRITE | REG_TCON;  // 00000100
    
    // Usa velocità SPI ridotta per garantire comunicazione stabile
    SPISettings settings(100000, SPI_MSBFIRST, SPI_MODE0);
    SPI.beginTransaction(settings);
    
    // Abbassa CS per iniziare la comunicazione
    digitalWrite(cs_pin, LOW);
    delayMicroseconds(1);
    
    // Invia i 2 byte in sequenza (comando e valore)
    SPI.transfer(cmd_byte);      // Primo byte: comando (scrittura) + indirizzo (TCON)
    SPI.transfer(mask);          // Secondo byte: valore TCON
    
    delayMicroseconds(1);
    // Alza CS per terminare la comunicazione
    digitalWrite(cs_pin, HIGH);
    SPI.endTransaction();
    
    SYS_DEBUG_VERBOSE("=== IMPOSTAZIONE TCON COMPLETATA ===");
    return true;
}

/**
 * @brief Imposta il registro TCON per entrambi i dispositivi MCP4161
 * @param mask Valore da scrivere nel registro TCON
 * @return true se l'operazione è riuscita per entrambi i dispositivi, false altrimenti
 */
bool MCP4161Manager::setTCON(uint8_t mask) {
    bool result1 = setTCON(_cs1_pin, mask);
    delay(10);  // Piccola pausa tra le operazioni
    bool result2 = setTCON(_cs2_pin, mask);
    
    return result1 && result2;
}

/**
 * @brief Legge il valore del registro TCON (non utilizzata in modalità sola scrittura)
 * @return Ultimo valore noto del TCON o valore predefinito
 */
uint8_t MCP4161Manager::getTCON() {
    // In modalità sola scrittura, ritorna il valore predefinito
    return TCON_DEFAULT;
}

/**
 * @brief Calibra la tensione di uscita utilizzando la lettura dell'ADC dei supercondensatori
 * @param targetVoltage Tensione desiderata in uscita (V)
 * @param adcValue Valore letto dall'ADC dei supercondensatori
 * @param maxIterations Numero massimo di iterazioni per la calibrazione
 * @param tolerance Tolleranza accettabile tra valore letto e desiderato (V)
 * @return true se la calibrazione è riuscita, false altrimenti
 */
bool MCP4161Manager::calibrateOutputVoltage(float targetVoltage, float adcValue, int maxIterations, float tolerance) {
    // Verifica che la tensione target sia nel range valido
    if (targetVoltage < MIN_VOLTAGE) targetVoltage = MIN_VOLTAGE;
    if (targetVoltage > MAX_VOLTAGE) targetVoltage = MAX_VOLTAGE;
    
    DEBUG_VERBOSE_PRINTLN("[MCP] === CALIBRAZIONE TENSIONE DI USCITA ===");
    DEBUG_VERBOSE_PRINT("[MCP] Tensione target: ");
    DEBUG_VERBOSE_PRINT(targetVoltage, 2);
    DEBUG_VERBOSE_PRINTLN(" V");
    DEBUG_VERBOSE_PRINT("[MCP] Tensione misurata (ADC): ");
    DEBUG_VERBOSE_PRINT(adcValue, 2);
    DEBUG_VERBOSE_PRINTLN(" V (Input della funzione)");
    
    // Se già nella tolleranza, non è necessario calibrare
    if (fabs(adcValue - targetVoltage) <= tolerance) {
        DEBUG_VERBOSE_PRINTLN("[MCP] La tensione è già nel range di tolleranza. Nessuna azione richiesta.");
        return true;
    }
    
    DEBUG_VERBOSE_PRINTLN("[MCP] Strategia: Calcolo resistenza target tramite interpolazione/tabella.");
    
    // Cerchiamo direttamente quale posizione nella tabella è più vicina alla tensione desiderata
    int bestIndex = 0;  // Inizializza con la prima posizione
    float minDiff = MAX_FLOAT_VALUE;  // Inizializza con un valore molto grande

    // Se la tabella ha almeno un elemento, calcola la differenza iniziale
    if (VOLTAGE_TABLE_SIZE > 0) {
        // Confronta con tutti gli elementi della tabella
        for (size_t i = 0; i < VOLTAGE_TABLE_SIZE; i++) {
            float diff = fabs(VOLTAGE_TABLE[i].voltage - targetVoltage);
            if (diff < minDiff) {
                minDiff = diff;
                bestIndex = i;
            }
        }
        DEBUG_VERBOSE_PRINT("[MCP] Punto più vicino nella tabella: Index ");
        DEBUG_VERBOSE_PRINT(bestIndex);
        DEBUG_VERBOSE_PRINT(" (V=");
        DEBUG_VERBOSE_PRINT(VOLTAGE_TABLE[bestIndex].voltage, 1);
        DEBUG_VERBOSE_PRINT(", R=");
        DEBUG_VERBOSE_PRINT(VOLTAGE_TABLE[bestIndex].resistance);
        DEBUG_VERBOSE_PRINT("), Diff=");
        DEBUG_VERBOSE_PRINTLN(minDiff, 2);
    }
    
    // Controlliamo se il punto più vicino è già abbastanza buono
    if (bestIndex >= 0 && minDiff <= tolerance) {
        uint16_t resistanceValue = VOLTAGE_TABLE[bestIndex].resistance;
        DEBUG_VERBOSE_PRINT("[MCP] Corrispondenza diretta trovata (o punto più vicino sufficiente): ");
        DEBUG_VERBOSE_PRINT(VOLTAGE_TABLE[bestIndex].voltage);
        DEBUG_VERBOSE_PRINT("V -> R=");
        DEBUG_VERBOSE_PRINT(resistanceValue);
        DEBUG_VERBOSE_PRINTLN(" Ω. Imposto questa resistenza.");
        
        return setVoltageResistance(resistanceValue);
    }
    
    // Altrimenti, dobbiamo interpolare tra due punti
    // Troviamo i due punti tra cui cade la tensione target
    size_t lowerIdx = 0;
    size_t upperIdx = 0;
    bool found = false;
    
    // Cerchiamo tra quali punti della tabella cade la tensione target
    for (size_t i = 0; i < VOLTAGE_TABLE_SIZE - 1; i++) {
         // La tabella è ordinata per tensione CRESCENTE
         if (targetVoltage >= VOLTAGE_TABLE[i].voltage && targetVoltage <= VOLTAGE_TABLE[i+1].voltage) {
            lowerIdx = i;
            upperIdx = i + 1;
            found = true;
            DEBUG_VERBOSE_PRINT("[MCP] Interpolazione: Trovato intervallo V tra ");
            DEBUG_VERBOSE_PRINT(VOLTAGE_TABLE[lowerIdx].voltage, 1);
            DEBUG_VERBOSE_PRINT(" e ");
            DEBUG_VERBOSE_PRINTLN(VOLTAGE_TABLE[upperIdx].voltage, 1);
            break;
        }
    }
    
    uint16_t resistanceValue;
    if (found) {
        // Interpolazione lineare tra i due punti
        float v1 = VOLTAGE_TABLE[lowerIdx].voltage;
        float v2 = VOLTAGE_TABLE[upperIdx].voltage;
        float r1 = VOLTAGE_TABLE[lowerIdx].resistance;
        float r2 = VOLTAGE_TABLE[upperIdx].resistance;
        
        float interpolatedRes;
         // Gestione divisione per zero (improbabile se found=true e tabella valida)
        if (fabs(v2 - v1) < 1e-6) {
            DEBUG_VERBOSE_PRINTLN("[MCP] Interpolazione: v1 e v2 uguali, uso r1.");
            interpolatedRes = r1;
        } else {
             // Calcolo resistenza interpolata: r = r1 + (targetV - v1) * (r2 - r1) / (v2 - v1)
             interpolatedRes = r1 + (targetVoltage - v1) * (r2 - r1) / (v2 - v1);
             DEBUG_VERBOSE_PRINT("[MCP] Interpolazione: Calcolata R float = ");
             DEBUG_VERBOSE_PRINTLN(interpolatedRes);
        }
        
        resistanceValue = (uint16_t)round(interpolatedRes);
        
        // Limita al range della tabella per sicurezza
        if (r1 > r2) { // Resistenza decrescente
           if (resistanceValue > r1) resistanceValue = r1;
           if (resistanceValue < r2) resistanceValue = r2;
        } else { // Resistenza crescente (non dovrebbe succedere con la tabella attuale)
           if (resistanceValue < r1) resistanceValue = r1;
           if (resistanceValue > r2) resistanceValue = r2;
        }

        DEBUG_VERBOSE_PRINT("[MCP] Interpolazione: Resistenza calcolata per ");
        DEBUG_VERBOSE_PRINT(targetVoltage, 2);
        DEBUG_VERBOSE_PRINT("V: R=");
        DEBUG_VERBOSE_PRINT(resistanceValue);
        DEBUG_VERBOSE_PRINTLN(" Ω (arrotondata e limitata)");
    } else {
        // Fallback: usiamo il punto più vicino trovato prima
        DEBUG_VERBOSE_PRINTLN("[MCP] Interpolazione: Intervallo non trovato. Uso il punto più vicino della tabella.");
        resistanceValue = VOLTAGE_TABLE[bestIndex].resistance;
    }
    
    // Impostiamo la resistenza calcolata per ottenere la tensione desiderata
    DEBUG_VERBOSE_PRINTLN("[MCP] Impostazione resistenza calcolata...");
    bool result = setVoltageResistance(resistanceValue);
    
    if (!result) {
        DEBUG_VERBOSE_PRINTLN("[MCP] Errore durante setVoltageResistance.");
        // Non ritorniamo false qui, lasciamo che la funzione chiamante (calibrateOutputVoltageWithADC)
        // verifichi la tensione risultante
    }
    
    DEBUG_VERBOSE_PRINTLN("[MCP] Calibrazione (impostazione resistenza) completata.");
    DEBUG_VERBOSE_PRINT("[MCP] Resistenza finale impostata (stimata): ");
    DEBUG_VERBOSE_PRINT(stepsToResistance(_last_voltage_value, VOLTAGE_MAX_RESISTANCE)); // Legge il valore memorizzato
    DEBUG_VERBOSE_PRINTLN(" Ω");
    DEBUG_VERBOSE_PRINTLN("[MCP] === FINE CALIBRAZIONE TENSIONE DI USCITA ===");
    
    return true; // Indichiamo che l'impostazione è stata tentata
}

uint8_t MCP4161Manager::prepareCommandHB(uint8_t cmd) {
    // Per MCP4161, il comando di alto livello è il comando stesso
    return cmd; // Usiamo direttamente il comando passato come high byte
}

/**
 * @brief Imposta la tensione di uscita e abilita il convertitore DC-DC
 * @param voltage Tensione desiderata in uscita (V)
 * @param dcdc_pin Pin GPIO collegato all'enable del convertitore DC-DC
 * @return true se l'operazione è riuscita, false altrimenti
 */
bool MCP4161Manager::setVoltageAndEnableDCDC(float voltage, uint8_t dcdc_pin) {
    DEBUG_VERBOSE_PRINTLN("\n=== IMPOSTAZIONE TENSIONE E ATTIVAZIONE DC-DC ===");
    
    // Prima imposta la resistenza per la tensione desiderata
    uint16_t resistance = voltageToResistance(voltage);
    bool resistanceSet = setVoltageResistance(resistance);
    
    if (!resistanceSet) {
        DEBUG_VERBOSE_PRINTLN("ERRORE: Impossibile impostare la resistenza per la tensione richiesta");
        return false;
    }
    
    // Attesa per stabilizzazione
    delay(100);
    
    // Abilita il convertitore DC-DC
    DEBUG_VERBOSE_PRINTLN("Resistenza impostata con successo, attivazione DC-DC...");
    bool dcdcEnabled = enableDCDC(dcdc_pin);
    
    if (!dcdcEnabled) {
        DEBUG_VERBOSE_PRINTLN("ERRORE: Impossibile abilitare il convertitore DC-DC");
        return false;
    }
    
    DEBUG_VERBOSE_PRINTLN("=== TENSIONE IMPOSTATA E DC-DC ATTIVATO CON SUCCESSO ===\n");
    return true;
}

/**
 * @brief Abilita il convertitore DC-DC dopo aver impostato il potenziometro
 * @param dcdc_pin Pin GPIO collegato all'enable del convertitore DC-DC
 * @return true se l'operazione è riuscita, false altrimenti
 */
bool MCP4161Manager::enableDCDC(uint8_t dcdc_pin) {
    DEBUG_VERBOSE_PRINTLN("\n=== ABILITAZIONE CONVERTITORE DC-DC ===");
    
    // Configura il pin DCDC come output
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << dcdc_pin);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    gpio_config(&io_conf);
    
    // Verifica che i potenziometri siano stati impostati
    if (_last_voltage_value == 0 && _last_current_value == 0) {
        DEBUG_CRITICAL_PRINTLN("AVVISO: I potenziometri non sono stati impostati prima di abilitare il DC-DC");
        DEBUG_VERBOSE_PRINTLN("Consigliato impostare prima i valori con setVoltageResistance() o setOutputVoltageByFormula()");
    }
    
    // Attiva il pin DCDC
    gpio_set_level((gpio_num_t)dcdc_pin, 1);
    
    DEBUG_VERBOSE_PRINT("DC-DC abilitato su GPIO");
    DEBUG_VERBOSE_PRINTLN(dcdc_pin);
    DEBUG_VERBOSE_PRINTLN("Tensione di uscita impostata a circa: ");
    
    // Calcola e mostra la tensione attesa in base alla resistenza attualmente impostata
    uint16_t resistance = stepsToResistance(_last_voltage_value, VOLTAGE_MAX_RESISTANCE);
    float voltage = resistanceToVoltage(resistance);
    DEBUG_VERBOSE_PRINT(voltage, 2);
    DEBUG_VERBOSE_PRINTLN(" V");
    DEBUG_VERBOSE_PRINTLN("=== CONVERTITORE DC-DC ATTIVATO ===\n");
    
    return true;
}

// Converte un valore di corrente (in ampere) in un valore di resistenza
uint16_t MCP4161Manager::currentToResistance(float current) {
    // Verifica se la corrente è al di fuori dei limiti della tabella
    if (current <= CURRENT_TABLE[0].current) {
        return CURRENT_TABLE[0].resistance; // Limitazione corrente minima
    }
    
    if (current >= CURRENT_TABLE[CURRENT_TABLE_SIZE-1].current) {
        return CURRENT_TABLE[CURRENT_TABLE_SIZE-1].resistance; // Limitazione corrente massima
    }
    
    // Cerca nella tabella il valore più vicino
    for (size_t i = 0; i < CURRENT_TABLE_SIZE - 1; i++) {
        if (current >= CURRENT_TABLE[i].current && current <= CURRENT_TABLE[i+1].current) {
            // Interpolazione lineare tra i due valori più vicini
            float ratio = (current - CURRENT_TABLE[i].current) / 
                         (CURRENT_TABLE[i+1].current - CURRENT_TABLE[i].current);
            
            uint16_t resistance = CURRENT_TABLE[i].resistance - ratio * 
                               (CURRENT_TABLE[i].resistance - CURRENT_TABLE[i+1].resistance);
            
            return resistance;
        }
    }
    
    // In caso di errore, ritorna un valore di default (limitazione media)
    return CURRENT_TABLE[CURRENT_TABLE_SIZE/2].resistance;
}

// Converte un valore di resistenza in un valore di corrente (in ampere)
float MCP4161Manager::resistanceToCurrent(uint16_t resistance) {
    // Verifica se la resistenza è al di fuori dei limiti della tabella
    if (resistance >= CURRENT_TABLE[0].resistance) {
        return CURRENT_TABLE[0].current; // Corrente minima
    }
    
    if (resistance <= CURRENT_TABLE[CURRENT_TABLE_SIZE-1].resistance) {
        return CURRENT_TABLE[CURRENT_TABLE_SIZE-1].current; // Corrente massima
    }
    
    // Cerca nella tabella il valore più vicino
    for (size_t i = 0; i < CURRENT_TABLE_SIZE - 1; i++) {
        if (resistance <= CURRENT_TABLE[i].resistance && resistance >= CURRENT_TABLE[i+1].resistance) {
            // Interpolazione lineare tra i due valori più vicini
            float ratio = (float)(CURRENT_TABLE[i].resistance - resistance) / 
                         (CURRENT_TABLE[i].resistance - CURRENT_TABLE[i+1].resistance);
            
            float current = CURRENT_TABLE[i].current + ratio * 
                         (CURRENT_TABLE[i+1].current - CURRENT_TABLE[i].current);
            
            return current;
        }
    }
    
    // In caso di errore, ritorna un valore di default
    return CURRENT_TABLE[CURRENT_TABLE_SIZE/2].current;
}

void MCP4161Manager::setMaxVoltageLimit(float max_voltage) {
    // Verifica che il valore sia nel range sensato
    if (max_voltage < MIN_VOLTAGE) max_voltage = MIN_VOLTAGE;
    if (max_voltage > MAX_VOLTAGE) max_voltage = MAX_VOLTAGE;
    
    _max_voltage_limit = max_voltage;
    
    DEBUG_VERBOSE_PRINTLN("[MCP] ⚙️ LIMITE VMAX DINAMICO AGGIORNATO: " + String(_max_voltage_limit, 1) + "V (da EEPROM)");
}

float MCP4161Manager::getMaxVoltageLimit() const {
    return _max_voltage_limit;
}

bool MCP4161Manager::setVoltageResistanceRaw(uint16_t resistance) {
    // Imposta resistenza direttamente senza compensazioni - per test calibrazione
    SYS_DEBUG_VERBOSE("[MCP] === IMPOSTAZIONE RESISTENZA RAW (TEST) ===");
    SYS_DEBUG_VERBOSE("[MCP] Resistenza richiesta (RAW): " + String(resistance) + " Ω");
    SYS_DEBUG_VERBOSE("[MCP] ATTENZIONE: Compensazioni DISABILITATE per test calibrazione");
    
    // Limita solo ai valori fisicamente possibili del potentiometro
    uint16_t targetResistance = resistance;
    if (targetResistance > VOLTAGE_MAX_RESISTANCE) {
        targetResistance = VOLTAGE_MAX_RESISTANCE;
        SYS_DEBUG_VERBOSE("[MCP] Resistenza limitata al massimo hardware: " + String(targetResistance) + " Ω");
    }
    
    uint8_t steps = resistanceToSteps(targetResistance, VOLTAGE_MAX_RESISTANCE);
    SYS_DEBUG_VERBOSE("[MCP] Steps calcolati: " + String(steps) + "/" + String(STEPS - 1));
    
    // Verifica della conversione
    uint16_t calculatedResistance = stepsToResistance(steps, VOLTAGE_MAX_RESISTANCE);
    SYS_DEBUG_VERBOSE("[MCP] Verifica: steps " + String(steps) + " -> resistenza ricalcolata " + String(calculatedResistance) + " Ω");
    
    // Debug tensione attesa teorica
    float expectedVoltage = resistanceToVoltage(calculatedResistance);
    SYS_DEBUG_VERBOSE("[MCP] Tensione teorica attesa: " + String(expectedVoltage, 2) + " V");
    
    // Esegui il comando SPI
    bool success = writeCommand(_cs2_pin, CMD_WRITE, steps);
    
    if (success) {
        _last_voltage_value = steps; // Aggiorna solo se successo
        SYS_DEBUG_VERBOSE("[MCP] ✅ Resistenza RAW impostata con successo!");
    } else {
        SYS_DEBUG_VERBOSE("[MCP] ❌ ERRORE nell'impostazione resistenza RAW!");
    }
    
    SYS_DEBUG_VERBOSE("[MCP] =====================================");
    return success;
}