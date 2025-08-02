/**
 * @file mcp4161_manager.h
 * @brief Driver per Potentiometri Digitali MCP4161 ad Alta Precisione
 * @author Marcello Mangione
 * @date 2024
 * 
 * @details Sistema completo per il controllo dei potentiometri digitali MCP4161
 *          utilizzati per regolazione fine di tensione e corrente nel sistema
 *          di ricarica supercondensatori SonicBoom.
 * 
 * @section mcp4161_overview Panoramica MCP4161
 * Il MCP4161 è un potentiometro digitale a 8-bit (256 posizioni) con:
 * - **Risoluzione**: 256 step per regolazione fine
 * - **Interfaccia**: SPI a 3-wire per comunicazione veloce
 * - **Resistenza**: 10kΩ (tensione) e 50kΩ (corrente) configurabili
 * - **Precisione**: ±1% INL tipica per controllo accurato
 * - **Tensione**: 2.7V-5.5V compatible con ESP32-C6
 * 
 * @section dual_pot_architecture Architettura Doppio Potentiometro
 * Il sistema utilizza due MCP4161 per controllo indipendente:
 * - **MCP4161 #1 (CS1)**: Controllo limite corrente (0-20A range)
 * - **MCP4161 #2 (CS2)**: Controllo tensione uscita (8-24V range)
 * 
 * @section voltage_control Sistema Controllo Tensione
 * Formula implementata per calcolo tensione uscita:
 * @code
 * VOUT = (A + B * (RTRIM / (RTRIM + C))) + VITRIM_OFFSET
 * Dove:
 * - A = 30.6 (costante base)
 * - B = 22.1 (fattore moltiplicativo)  
 * - C = 0.023 (costante denominatore)
 * - VITRIM_OFFSET = 0.230 (offset calibrazione)
 * - RTRIM = resistenza potentiometro (0-10kΩ)
 * @endcode
 * 
 * @section current_protection Protezione Sovracorrente
 * Sistema integrato di protezione corrente:
 * - **Range**: 0-20A con risoluzione 80mA/step
 * - **Risposta**: Immediata <1ms per protezione hardware
 * - **Recovery**: Automatico dopo riduzione carico
 * - **Calibrazione**: Algoritmo adattivo per precisione
 * 
 * @section calibration_system Sistema Calibrazione Automatica
 * Algoritmo iterativo per calibrazione feedback ADC:
 * 1. **Lettura Stato**: Acquisizione tensione/corrente correnti
 * 2. **Calcolo Errore**: Differenza target vs misurato
 * 3. **Correzione**: Aggiustamento step proporzionale errore
 * 4. **Convergenza**: Iterazione fino a tolleranza raggiunta
 * 5. **Verifica**: Controllo stabilità finale
 * 
 * @section usage_example Esempio di Utilizzo
 * @code
 * // Inizializzazione
 * MCP4161Manager mcp(PIN_CS1, PIN_CS2);
 * mcp.begin(12.0f, PIN_DCDC_EN);
 * 
 * // Impostazione tensione
 * mcp.setOutputVoltageByFormula(14.5f);
 * 
 * // Protezione corrente  
 * mcp.setOverCurrentProtection(15.0f);
 * 
 * // Calibrazione automatica
 * float adc_reading = ADCManager::readVoltage(3);
 * mcp.calibrateOutputVoltage(14.5f, adc_reading, 10, 0.1f);
 * @endcode
 * 
 * @note I potentiometri sono configurati per funzionamento fail-safe:
 *       in caso di errore SPI rimangono sulla posizione precedente
 * 
 * @warning Le modifiche di tensione sono permanenti fino al next reset -
 *          utilizzare con attenzione e sempre con protezioni attive
 * 
 * @see config.h per definizioni pin CS specifici del progetto
 * @see supercap_charger.h per integrazione nel sistema di ricarica
 */

#ifndef MCP4161_MANAGER_H
#define MCP4161_MANAGER_H

#include <Arduino.h>
#include <SPI.h>
#include <functional>

// Comandi MCP4161
#define CMD_WRITE      0x00    // 00xx xxxx
#define CMD_READ       0xC0    // 11xx xxxx

// Registri MCP4161
#define REG_WIPER0     0x00    // Wiper 0 register
#define REG_TCON       0x04    // Terminal Control Register

// Bit del registro TCON
#define TCON_A_CONN    0x80    // Terminale A connesso (1) o disconnesso (0)
#define TCON_B_CONN    0x40    // Terminale B connesso (1) o disconnesso (0)
#define TCON_WIPER_CONN 0x20   // Wiper connesso (1) o disconnesso (0)
#define TCON_SHUTDOWN  0x02    // Shutdown abilitato (1) o disabilitato (0)
#define TCON_DEFAULT   0xFF    // Valore default: tutti i terminali connessi

namespace {
    // Costanti per il range di tensione supportato
    constexpr float MIN_VOLTAGE = 8.0f;  // Tensione minima in V
    constexpr float MAX_VOLTAGE = 24.0f; // Tensione massima in V

    // Tensioni di riferimento
    constexpr float VREF = 2.5f;   // Tensione di riferimento in V
    constexpr float VONOM = 24.0f; // Tensione nominale in V

    // Costanti per il calcolo della formula
    constexpr float A_CONSTANT = 30.6f;
    constexpr float B_CONSTANT = 22.1f;
    constexpr float C_CONSTANT = 0.023f;
    constexpr float VITRIM_OFFSET = 0.230f;
}

class MCP4161Manager {
public:
    // Costanti per le resistenze massime dei potenziometri
    static const uint16_t MAX_VOLTAGE_RESISTANCE = 10000; // Resistenza massima per il controllo della tensione (10kΩ)
    static const uint16_t MAX_CURRENT_RESISTANCE = 50000; // Resistenza massima per il controllo della corrente (50kΩ)
    static const uint16_t VOLTAGE_MAX_RESISTANCE = MAX_VOLTAGE_RESISTANCE;
    static const uint16_t CURRENT_MAX_RESISTANCE = MAX_CURRENT_RESISTANCE;
    
    /**
     * @brief Costruttore per il gestore MCP4161
     * @param cs1_pin Pin CS per il primo MCP4161 (corrente)
     * @param cs2_pin Pin CS per il secondo MCP4161 (tensione)
     */
    MCP4161Manager(uint8_t cs1_pin, uint8_t cs2_pin);

    /**
     * @brief Inizializza l'MCP4161
     * @param initial_voltage Tensione iniziale da impostare (opzionale, predefinita 10.0V)
     * @param dcdc_pin Pin GPIO per abilitare il convertitore DC-DC (0 per non abilitare)
     * @return true se l'inizializzazione è avvenuta con successo
     */
    bool begin(float initial_voltage = 10.0f, uint8_t dcdc_pin = 0);

    /**
     * @brief Imposta la resistenza per il controllo della corrente
     * @param resistance Valore della resistenza in ohm
     * @return true se l'operazione è riuscita, false altrimenti
     */
    bool setCurrentResistance(uint16_t resistance);

    /**
     * @brief Imposta la resistenza per il controllo della tensione
     * @param resistance Valore della resistenza in ohm
     * @return true se l'operazione è riuscita, false altrimenti
     */
    bool setVoltageResistance(uint16_t resistance);

    /**
     * @brief Imposta la tensione di uscita utilizzando la formula fornita
     * @param voltage Tensione desiderata in V
     * @return true se l'operazione è riuscita, false altrimenti
     */
    bool setOutputVoltageByFormula(float voltage);

    /**
     * @brief Ottiene la tensione di uscita attuale
     * @return Tensione di uscita in V
     */
    float getOutputVoltage();

    /**
     * @brief Imposta la protezione da sovracorrente
     * @param current_threshold Soglia di corrente in A
     * @return true se l'operazione è riuscita, false altrimenti
     */
    bool setOverCurrentProtection(float current_threshold);

    /**
     * @brief Ottiene la resistenza attuale del controllo tensione
     * @return Valore della resistenza in ohm
     */
    uint16_t getVoltageResistance();

    /**
     * @brief Ottiene la resistenza attuale del controllo corrente
     * @return Valore della resistenza in ohm
     */
    uint16_t getCurrentResistance();

    /**
     * @brief Imposta entrambe le resistenze al minimo
     */
    void setMinimumResistance();

    /**
     * @brief Imposta entrambe le resistenze al massimo
     */
    void setMaximumResistance();

    /**
     * @brief Imposta il registro TCON per controllare i terminali
     * @param mask Maschera di bit per il registro TCON
     * @return true se l'operazione è riuscita, false altrimenti
     */
    bool setTCON(uint8_t mask = TCON_DEFAULT);

    /**
     * @brief Ottiene il valore attuale del registro TCON
     * @return Valore del registro TCON
     */
    uint8_t getTCON();

    /**
     * @brief Imposta il registro TCON per un dispositivo specifico
     * @param cs_pin Pin CS del dispositivo
     * @param mask Valore da scrivere nel registro TCON
     * @return true se l'operazione è riuscita, false altrimenti
     */
    bool setTCON(uint8_t cs_pin, uint8_t mask);

    /**
     * @brief Calibra la tensione di uscita utilizzando la lettura dell'ADC dei supercondensatori
     * @param targetVoltage Tensione desiderata in uscita (V)
     * @param adcValue Valore letto dall'ADC dei supercondensatori
     * @param maxIterations Numero massimo di iterazioni per la calibrazione
     * @param tolerance Tolleranza accettabile tra valore letto e desiderato (V)
     * @return true se la calibrazione è riuscita, false altrimenti
     */
    bool calibrateOutputVoltage(float targetVoltage, float adcValue, int maxIterations = 10, float tolerance = 0.1f);
    
    /**
     * @brief Converte un valore in step in valore di resistenza
     * @param steps Valore in step (0-255)
     * @param maxResistance Valore massimo di resistenza (per scaling)
     * @return Valore di resistenza in Ohm
     */
    uint16_t stepsToResistance(uint8_t steps, uint16_t maxResistance);
    
    /**
     * @brief Imposta il valore del potenziometro (reso pubblico per calibrazione)
     * @param cs_pin Pin CS del potenziometro da controllare
     * @param command Comando da inviare
     * @param value Valore da impostare (0-255)
     * @return true se l'operazione è riuscita, false altrimenti
     */
    bool writeCommand(uint8_t cs_pin, uint8_t command, uint8_t value);
    
    /**
     * @brief Converte una tensione in un valore di resistenza usando la tabella
     * @param voltage Tensione in V
     * @return Valore della resistenza in ohm
     */
    uint16_t voltageToResistance(float voltage);
    
    /**
     * @brief Predice la corrente che risulterebbe da una tensione specifica
     * @param voltage Tensione da valutare in V
     * @param supercap_voltage Tensione attuale del supercondensatore in V (opzionale)
     * @return Corrente predetta in A
     */
    float predictCurrentFromVoltage(float voltage, float supercap_voltage = 0.0f);
    
    /**
     * @brief Calcola la tensione massima sicura per una corrente specifica
     * @param max_current Corrente massima consentita in A
     * @return Tensione massima sicura in V
     */
    float calculateMaxSafeVoltageForCurrent(float max_current);
    
    /**
     * @brief Callback per ottenere la tensione attuale del supercondensatore
     * @return Tensione attuale del supercondensatore in V
     */
    float getCurrentSupercapVoltage();
    
    /**
     * @brief Imposta il callback per ottenere la tensione del supercondensatore
     * @param callback Funzione callback
     */
    void setSupercapVoltageCallback(std::function<float()> callback);
    
    /**
     * @brief Imposta il gap massimo sicuro tra DC/DC e supercondensatore
     * @param max_gap Gap massimo in V (default: 2.0V)
     */
    void setMaxSafeGap(float max_gap);
    
    /**
     * @brief Ottiene il gap massimo sicuro attualmente impostato
     * @return Gap massimo sicuro in V
     */
    float getMaxSafeGap() const;
    
    /**
     * @brief Verifica se il supercap è pronto per l'attivazione DC/DC
     * @param supercap_voltage Tensione attuale del supercondensatore
     * @return true se è sicuro attivare il DC/DC, false altrimenti
     */
    bool isSupercapReadyForDCDC(float supercap_voltage = 0.0f);
    
    /**
     * @brief Calcola la tensione minima sicura per iniziare DC/DC
     * @return Tensione minima supercap per attivazione DC/DC sicura
     */
    float getMinSupercapVoltageForDCDC() const;
    
    /**
     * @brief Imposta la tensione minima del supercap per attivazione DC/DC
     * @param min_voltage Tensione minima supercap in V (default: 7.5V)
     */
    void setMinSupercapVoltageForDCDC(float min_voltage);
    
    /**
     * @brief Converte una resistenza in un valore di tensione usando la tabella
     * @param resistance Valore della resistenza in ohm
     * @return Tensione in V
     */
    float resistanceToVoltage(uint16_t resistance);
    
    /**
     * @brief Abilita il convertitore DC-DC dopo aver impostato il potenziometro
     * @param dcdc_pin Pin GPIO collegato all'enable del convertitore DC-DC
     * @return true se l'operazione è riuscita, false altrimenti
     */
    bool enableDCDC(uint8_t dcdc_pin);
    
    /**
     * @brief Imposta la tensione di uscita e abilita il convertitore DC-DC
     * @param voltage Tensione desiderata in uscita (V)
     * @param dcdc_pin Pin GPIO collegato all'enable del convertitore DC-DC
     * @return true se l'operazione è riuscita, false altrimenti
     */
    bool setVoltageAndEnableDCDC(float voltage, uint8_t dcdc_pin);

    /**
     * @brief Imposta il limite massimo di tensione dinamicamente
     * @param max_voltage Tensione massima consentita in V (da EEPROM vmax)
     */
    void setMaxVoltageLimit(float max_voltage);
    
    /**
     * @brief Ottiene il limite massimo di tensione attuale
     * @return Tensione massima consentita in V
     */
    float getMaxVoltageLimit() const;
    
    /**
     * @brief Imposta resistenza senza compensazioni per test calibrazione
     * @param resistance Resistenza in ohm da impostare direttamente
     * @return true se l'operazione è riuscita, false altrimenti
     */
    bool setVoltageResistanceRaw(uint16_t resistance);

    /**
     * @brief Converte un valore di corrente in un valore di resistenza
     * @param current Valore di corrente in ampere
     * @return Valore di resistenza corrispondente
     */
    uint16_t currentToResistance(float current);
    
    /**
     * @brief Converte un valore di resistenza in un valore di corrente
     * @param resistance Valore di resistenza
     * @return Valore di corrente in ampere
     */
    float resistanceToCurrent(uint16_t resistance);
    
    // Pin di controllo per i potenziometri (resi pubblici per la calibrazione)
    uint8_t _cs1_pin;          ///< Pin CS1 (per controllo corrente)
    uint8_t _cs2_pin;          ///< Pin CS2 (per controllo tensione)
    
    /**
     * @brief Legge il valore attuale dal potenziometro
     * @param cs_pin Pin CS del potenziometro
     * @param command Comando da inviare (CMD_READ)
     * @return Valore letto (0-255)
     */
    uint8_t readValue(uint8_t cs_pin, uint8_t command);

private:
    static const uint16_t STEPS = 256;                      ///< Numero di step del potenziometro (8-bit: 0-255 -> 256 valori)
    
    // Costanti SPI e delay
    static const uint32_t SPI_CLOCK = 100000;  // 100 kHz
    static const uint8_t SPI_MODE = 0;         // Mode 0 (CPOL=0, CPHA=0)
    static const uint8_t SPI_BIT_ORDER = MSBFIRST;
    
    // Callback per ottenere tensione supercondensatore
    std::function<float()> _supercap_voltage_callback;     ///< Callback per tensione supercondensatore
    
    // Gap massimo sicuro
    float _max_safe_gap = 2.0f;                            ///< Gap massimo sicuro (V)
    
    // Tensione minima per attivazione DC/DC
    float _min_supercap_for_dcdc = 7.5f;                   ///< Tensione minima supercap per DC/DC (V)
    static const uint32_t SPI_COMMAND_DELAY_US = 100;  // 100 us tra i comandi
    
    bool _spi_initialized = true;  // Assumiamo che SPI.begin() l'abbia inizializzato

    // Costanti per la conversione tensione-resistenza
    static const uint16_t F_CONSTANT = 20000;  ///< Costante F dalla tabella
    static const uint16_t G_CONSTANT = 1000;   ///< Costante G dalla tabella

    uint8_t _last_voltage_value = 64;  // Valore iniziale: un quarto della scala (64)
    uint8_t _last_current_value = 64;  // Valore iniziale: un quarto della scala (64)
    float _max_voltage_limit = 24.0f;  // Limite massimo tensione dinamico (default MAX_VOLTAGE)
    
    /**
     * @brief Prepara il comando corretto per l'MCP4161
     * @param cmd Comando da inviare (es. CMD_WRITE, CMD_READ)
     * @param addr Indirizzo del registro a cui accedere
     * @param data Dati da scrivere (usato solo per comandi di scrittura)
     * @param buffer Array di output che conterrà i byte da inviare
     */
    void prepareCommand(uint8_t cmd, uint8_t addr, uint8_t data, uint8_t* buffer);
    
    /**
     * @brief Prepara l'high byte del comando
     * @param cmd Comando da convertire in high byte
     * @return High byte del comando
     */
    uint8_t prepareCommandHB(uint8_t cmd);
    
    /**
     * @brief Converte un valore di resistenza in step del potenziometro
     * @param resistance Valore di resistenza in Ohm
     * @param maxResistance Valore massimo di resistenza (per scaling)
     * @return Valore in step (0-255)
     */
    uint8_t resistanceToSteps(uint16_t resistance, uint16_t maxResistance);

    /**
     * @brief Calcola la resistenza necessaria per una data tensione usando la formula
     * @param voltage Tensione desiderata in V
     * @return Valore della resistenza in ohm
     */
    uint16_t calculateResistanceByFormula(float voltage);

    /**
     * @brief Calcola il valore di Rtrim per la protezione da sovracorrente
     * @param current_threshold Soglia di corrente in A
     * @return Valore di Rtrim in kΩ
     */
    float calculateRtrim(float current_threshold);
};

#endif // MCP4161_MANAGER_H