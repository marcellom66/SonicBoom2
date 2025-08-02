/**
 * @file gpio_manager.h
 * @brief Gestione dei pin GPIO del sistema Sonic_Boom
 * @author Marcello Mangione
 * @date 2023
 * 
 * Questo file contiene le funzioni necessarie per l'inizializzazione
 * e la gestione dei pin GPIO dell'ESP32-C6 utilizzati dal sistema.
 */

#ifndef GPIO_MANAGER_H
#define GPIO_MANAGER_H

#include <Arduino.h>
#include "../core/config.h"

/**
 * @brief Inizializza tutti i pin GPIO definiti in config.h
 * 
 * Questa funzione configura tutti i pin GPIO utilizzati dal sistema,
 * impostando la modalità (input/output) e lo stato iniziale.
 * 
 * @return void
 */
void initializeGPIO();

/**
 * @brief Inizializza i pin SPI per i potentiometri digitali
 * 
 * Configura i pin utilizzati per la comunicazione SPI con i
 * potentiometri digitali MCP4161.
 * 
 * @return void
 */
void initSPIPins();

/**
 * @brief Inizializza i pin per i sensori di temperatura (OneWire)
 * 
 * Configura il pin utilizzato per la comunicazione OneWire con
 * i sensori di temperatura.
 * 
 * @return void
 */
void initTempSensorPins();

/**
 * @brief Inizializza i pin di controllo alimentazione
 * 
 * Configura i pin utilizzati per controllare le sorgenti di
 * alimentazione (batteria, pannello solare, alimentatore DC).
 * 
 * @return void
 */
void initPowerControlPins();

/**
 * @brief Inizializza i pin ADC per le misurazioni
 * 
 * Configura i pin ADC utilizzati per misurare tensioni e correnti.
 * 
 * @return void
 */
void initADCPins();

/**
 * @brief Inizializza i pin dell'interfaccia utente
 * 
 * Configura i pin utilizzati per i pulsanti e il display I2C.
 * 
 * @return void
 */
void initUIPins();

/**
 * @defgroup power_control Controllo fonti di alimentazione
 * @brief Funzioni per controllare le diverse fonti di alimentazione
 * @{
 */

/**
 * @brief Attiva l'alimentazione tramite DC-DC
 * 
 * @return bool true se attiva, false se disattiva
 */
bool enableDCDC();

/**
 * @brief Disattiva l'alimentazione tramite DC-DC
 * 
 * @return void
 */
void disableDCDC();

/**
 * @brief Verifica se l'alimentazione DC-DC è attiva
 * 
 * @return bool true se attiva, false se disattiva
 */
bool isDCDCEnabled();

/**
 * @brief Attiva l'alimentazione tramite batteria
 * 
 * @return bool true se attiva, false se disattiva
 */
bool enableBattery();

/**
 * @brief Disattiva l'alimentazione tramite batteria
 * 
 * @return void
 */
void disableBattery();

/**
 * @brief Verifica se l'alimentazione da batteria è attiva
 * 
 * @return bool true se attiva, false se disattiva
 */
bool isBatteryEnabled();

/**
 * @brief Attiva l'alimentazione tramite pannello solare
 * 
 * @return bool true se attiva, false se disattiva
 */
bool enableSolar();

/**
 * @brief Disattiva l'alimentazione tramite pannello solare
 * 
 * @return void
 */
void disableSolar();

/**
 * @brief Verifica se l'alimentazione da pannello solare è attiva
 * 
 * @return bool true se attiva, false se disattiva
 */
bool isSolarEnabled();

/**
 * @brief Disattiva tutte le fonti di alimentazione
 * 
 * @return bool true se disattiva, false se attiva
 */
bool disableAllPowerSources();

/**
 * @brief Imposta la fonte di alimentazione attiva
 * 
 * Disattiva tutte le altre fonti e attiva solo quella specificata
 * 
 * @param source 0 = nessuna, 1 = batteria, 2 = solare, 3 = DC-DC
 * @return void
 */
void setPowerSource(uint8_t source);

/** @} */

#endif // GPIO_MANAGER_H