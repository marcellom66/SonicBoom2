/**
 * @file adc_manager.h
 * @brief Sistema di Gestione ADC Multi-Canale ad Alta Precisione per ESP32-C6
 * @author Marcello Mangione
 * @date 2024
 * 
 * @details Sistema completo per la gestione dei convertitori ADC dell'ESP32-C6 
 *          ottimizzato per monitoraggio precisione di parametri elettrici critici
 *          in sistemi di accumulo energetico con supercondensatori.
 * 
 * @section adc_architecture Architettura Sistema ADC
 * Il sistema gestisce 5 canali ADC specializzati:
 * - **Canale 0**: Tensione batteria (12V nominale) con partitore 49k/11k
 * - **Canale 1**: Corrente di sistema (±20A) tramite sensore dedicato
 * - **Canale 2**: Tensione pannello solare (12-18V) con partitore 49k/11k  
 * - **Canale 3**: Tensione supercondensatori (0-15V) con partitore 49k/11k
 * - **Canale 4**: Tensione chiave abilitazione sistema con partitore 49k/11k
 * 
 * @section precision_features Caratteristiche di Precisione
 * - **Risoluzione**: 12-bit (4096 livelli) per massima accuratezza
 * - **Calibrazione**: Fattori di correzione specifici per ogni canale
 * - **Filtraggio**: Media mobile e campionamento multiplo per stabilità
 * - **Compensazione**: Correzione automatica offset e derive termiche
 * - **Interpolazione**: Algoritmi avanzati per conversione corrente non-lineare
 * 
 * @section current_monitoring Sistema Monitoraggio Corrente
 * Implementa conversione specializzata per sensore di corrente:
 * - **Range**: ±20A con risoluzione <100mA
 * - **Offset Compensation**: Correzione automatica punto zero (219mV)
 * - **Slope Calibration**: Fattore 24mV/A calibrato su hardware reale
 * - **Lookup Table**: Interpolazione multi-punto per linearità ottimale
 * 
 * @section hardware_integration Integrazione Hardware
 * Progettato per partitori resistivi specifici ESP32-C6:
 * - **Partitore Principale**: R1=49kΩ, R2=11kΩ (fattore 5.45)
 * - **Impedenza Ingresso**: Alta impedenza per minimizzare carico
 * - **Filtraggio Analogico**: Capacità parassite per anti-aliasing
 * - **Protezione ESD**: Diodi di protezione su tutti gli ingressi
 * 
 * @section usage_example Esempio di Utilizzo
 * @code
 * // Inizializzazione sistema ADC
 * ADCManager::init();
 * 
 * // Lettura singolo canale
 * float battery_voltage = ADCManager::readVoltage(0, true);
 * float charging_current = ADCManager::readCurrentAmpere();
 * 
 * // Lettura tutti i canali
 * ADCManager::ADCValues values = ADCManager::readAllChannels();
 * 
 * // Debug e calibrazione
 * ADCManager::enableCurrentDebug(true, 500);
 * ADCManager::calibrateCurrentSensor();
 * @endcode
 * 
 * @note Tutti i fattori di calibrazione sono definiti in config.h e 
 *       possono essere aggiornati senza ricompilazione del modulo
 * 
 * @warning Le letture ADC sono critiche per la sicurezza del sistema -
 *          verificare sempre la calibrazione prima dell'uso in produzione
 * 
 * @see config.h per fattori di calibrazione ADC specifici
 * @see main.cpp per integrazione nel loop principale
 */

#ifndef ADC_MANAGER_H
#define ADC_MANAGER_H

#include <Arduino.h>
#include "../core/config.h"

/**
 * @brief Namespace per il gestore ADC
 */
namespace ADCManager {

    // Costanti
    constexpr float VOLTAGE_DIVIDER_FACTOR = 5.45f; // (49k + 11k) / 11k
    constexpr uint8_t NUM_ADC_CHANNELS = 5;         // Canali da 0 a 4
    constexpr uint8_t ADC_RESOLUTION = 12;          // Risoluzione 12-bit (0-4095)
    constexpr float ADC_REFERENCE = 3.3f;           // Tensione di riferimento in Volt

    // Costanti per la conversione corrente
    constexpr float CURRENT_MONITOR_OFFSET_MV = 219.0f;  // Offset in mV a 0A (valore effettivamente letto dal sensore)
    constexpr float CURRENT_MONITOR_SLOPE = 24.0f;       // mV per Ampere (12mV ogni 0.5A, misurato dal tester)
    
    // Struttura per la tabella di calibrazione corrente
    constexpr uint8_t MAX_CURRENT_CAL_POINTS = 20; // Massimo numero di punti di calibrazione
    
    // Struttura per memorizzare un punto della tabella di calibrazione corrente
    struct CurrentCalibrationPoint {
        uint16_t adcValue;    // Valore ADC grezzo
        float current;        // Corrente in Ampere
    };

    // Mappatura dei fattori di calibrazione dai valori definiti in config.h
    const float ADC_CALIBRATION_FACTORS[NUM_ADC_CHANNELS] = {
        ADC_VBATT_FACTOR,     // Canale 0: Batteria
        1.0f,                 // Canale 1: Corrente (nessun partitore, segnale diretto)
        ADC_VSOLAR_FACTOR,    // Canale 2: Pannello solare
        ADC_VSUPERCAP_FACTOR, // Canale 3: Supercondensatori
        ADC_VKEY_FACTOR       // Canale 4: Pulsanti
    };

    // Nomi descrittivi per i canali ADC
    extern const char* ADC_CHANNEL_NAMES[NUM_ADC_CHANNELS];

    // Struttura per memorizzare i valori ADC
    struct ADCValues {
        uint16_t raw[NUM_ADC_CHANNELS];    // Valori grezzi (0-4095)
        float voltage[NUM_ADC_CHANNELS];   // Tensione corretta in Volt
        float current;                     // Corrente calcolata in Ampere per il canale 1
    };

    /**
     * @brief Inizializza i canali ADC
     * 
     * Configura tutti i canali ADC con la risoluzione appropriata e predispone
     * la lettura iniziale dei valori.
     * 
     * @return true se l'inizializzazione è avvenuta con successo
     */
    bool init();

    /**
     * @brief Legge un singolo canale ADC
     * 
     * @param channel Canale ADC da leggere (0-4)
     * @param applyCorrection Se true, applica la correzione del partitore
     * @return Valore ADC letto (grezzo se applyCorrection=false, altrimenti corretto)
     */
    uint16_t readChannel(uint8_t channel, bool applyCorrection = false);

    /**
     * @brief Legge un singolo canale ADC e converte in volt
     * 
     * @param channel Canale ADC da leggere (0-4)
     * @param applyCorrection Se true, applica la correzione del partitore
     * @return Valore in volt
     */
    float readVoltage(uint8_t channel, bool applyCorrection = true);

    /**
     * @brief Converte la tensione del monitor di corrente in Ampere
     * 
     * @param voltage_mv Tensione in millivolt dal monitor di corrente
     * @return Corrente in Ampere
     */
    float convertToCurrentAmpere(float voltage_mv);

    /**
     * @brief Converte direttamente il valore ADC grezzo in Ampere
     * 
     * @param rawAdc Valore ADC grezzo (0-4095)
     * @return Corrente in Ampere
     */
    float convertRawADCToCurrentAmpere(uint16_t rawAdc);

    /**
     * @brief Interpola il valore di corrente da un valore ADC usando la tabella di calibrazione
     * 
     * @param adcValue Valore ADC grezzo
     * @return Corrente in Ampere, interpolata dalla tabella
     */
    float interpolateCurrentFromADC(uint16_t adcValue);

    /**
     * @brief Legge il canale di corrente e converte in Ampere
     * 
     * @return Corrente in Ampere
     */
    float readCurrentAmpere();

    /**
     * @brief Legge tutti i canali ADC contemporaneamente
     * 
     * @param applyCorrection Se true, applica la correzione del partitore
     * @return Struttura ADCValues con tutti i valori letti
     */
    ADCValues readAllChannels(bool applyCorrection = true);

    /**
     * @brief Ottiene l'ultimo valore letto per un canale senza effettuare una nuova lettura
     * 
     * @param channel Canale ADC (0-4)
     * @return Ultimo valore letto (grezzo)
     */
    uint16_t getLastRawValue(uint8_t channel);

    /**
     * @brief Ottiene l'ultimo valore di tensione per un canale senza effettuare una nuova lettura
     * 
     * @param channel Canale ADC (0-4)
     * @return Ultimo valore di tensione in volt
     */
    float getLastVoltage(uint8_t channel);

    /**
     * @brief Ottiene l'ultima corrente calcolata senza effettuare una nuova lettura
     * 
     * @return Ultima corrente calcolata in Ampere
     */
    float getLastCurrent();

    /**
     * @brief Stampa i valori ADC sulla porta seriale
     * 
     * Funzione di utilità per il debug che stampa tutti i valori ADC
     * sulla porta seriale.
     */
    void printValues();

    /**
     * @brief Aggiorna i valori ADC e stampa periodicamente i risultati
     * 
     * Da chiamare nel loop principale.
     */
    void update();

    /**
     * @brief Attiva/disattiva il debug dettagliato del canale di corrente
     * 
     * @param enabled Se true, attiva il debug dettagliato
     * @param interval_ms Intervallo in millisecondi tra le stampe di debug (default: 1000ms)
     */
    void enableCurrentDebug(bool enabled, unsigned long interval_ms = 1000);

    /**
     * @brief Funzione dedicata al debug del sensore di corrente
     * 
     * Effettua più letture consecutive del sensore di corrente
     * e stampa valori dettagliati utili per il debug.
     * 
     * @param numReadings Numero di letture da effettuare
     */
    void debugCurrentSensor(uint8_t numReadings = 5);

    /**
     * @brief Procedura interattiva di calibrazione del sensore di corrente
     * 
     * Guida l'utente attraverso un processo di calibrazione via terminale seriale
     * che crea una tabella di riferimento per la conversione corrente-tensione.
     * 
     * @return true se la calibrazione è stata completata con successo
     */
    bool calibrateCurrentSensor();

    // Funzioni per la calibrazione e interpolazione della corrente
    float calculateCurrentFromRegression(uint16_t adcValue);

    // Funzioni per la gestione del debug
    void enablePrintValues(bool enabled);
}

#endif // ADC_MANAGER_H 