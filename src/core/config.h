/**
 * @file config.h
 * @brief Configurazione hardware e parametri globali del sistema SonicBoom
 * @author Marcello Mangione  
 * @date 2024
 * 
 * @details Configurazione centralizzata di tutto il sistema SonicBoom per ESP32-C6.
 *          Contiene definizioni hardware, parametri operativi, temporizzazioni
 *          e costanti di calibrazione organizzate in gruppi logici.
 * 
 * @section config_organization Organizzazione Configurazione
 * - **Pin Definitions**: Mappatura GPIO specifica per ESP32-C6
 * - **ADC Configuration**: Fattori calibrazione per conversioni accurate
 * - **System Parameters**: Limiti operativi e soglie sicurezza
 * - **Timing Configuration**: Intervalli ottimizzati per prestazioni
 * - **Network Settings**: Configurazione WiFi e comunicazione
 * - **Hardware IDs**: Identificatori per periferiche multiple
 * 
 * @section hardware_mapping Mappatura Hardware ESP32-C6
 * La configurazione è ottimizzata per la piattaforma RISC-V ESP32-C6 con:
 * - **GPIO Multi-funzione**: Pin condivisi con funzioni specifiche
 * - **ADC Alta Risoluzione**: 12-bit con fattori calibrazione precisi
 * - **SPI Hardware**: Comunicazione ad alta velocità con MCP4161
 * - **OneWire Dedicato**: Bus sensori temperatura DS18B20
 * - **I2C Display**: Interfaccia utente locale
 * 
 * @section safety_parameters Parametri di Sicurezza
 * - **Limiti Tensione**: Protezione supercondensatori (max 15V)
 * - **Limiti Corrente**: Protezione sovracorrente (max 20A)
 * - **Limiti Temperatura**: Protezione termica (max 60°C)
 * - **Tolleranze Calibrazione**: Precisione ±0.3V nominale
 * 
 * @note Tutte le configurazioni sono validate per uso in ambiente marino
 *       con particolare attenzione a umidità, corrosione e stabilità WiFi
 * 
 * @warning Modifiche ai pin GPIO richiedono verifica compatibilità hardware
 *          e aggiornamento documentazione di sistema
 * 
 * @see main.cpp per utilizzo configurazioni hardware
 * @see supercap_charger.h per parametri sistema di ricarica
 */

#ifndef CONFIG_H
#define CONFIG_H

/**
 * @defgroup pin_definitions Definizione pin
 * @brief Pin fisici ESP32-C6 utilizzati dal sistema
 * @{
 */
/** @brief Pin per clock SPI */
#define PIN_SCLK      19   // GPIO19_SDIOCLK
/** @brief Pin per MOSI SPI */
#define PIN_MOSI      18   // GPIO18_SDIOCMD
/** @brief Pin per MISO SPI */
#define PIN_MISO      21  // GPIO21_SDI0DATA1
/** @brief Pin per primo chip select (MCP4161) */
#define PIN_CS1       20   // GPIO20_SDIODATA0 (primo MCP4161)
/** @brief Pin per secondo chip select (MCP4161) */
#define PIN_CS2       22  // GPIO22_SDIODATA2 (secondo MCP4161)
/** @} */

/**
 * @defgroup temp_sensors_pins Pin sensori temperatura
 * @brief Pin per il bus OneWire di comunicazione con sensori temperatura
 * @{
 */
/** @brief Pin per il bus OneWire */
#define PIN_ONEWIRE   23  // GPIO23_SDIODATA3
/** @} */

/**
 * @defgroup power_control_pins Pin controllo alimentazione
 * @brief Pin per il controllo delle sorgenti di alimentazione
 * @{
 */
/** @brief Pin attivazione alimentazione da batteria */
#define PIN_ON_BATT   8  // GPIO8_BOOT
/** @brief Pin attivazione alimentazione da pannello solare */
#define PIN_ON_SOLAR  10  // GPIO10
/** @brief Pin attivazione alimentazione da alimentatore DC */
#define PIN_ON_DC     11  // GPIO11
/** @} */

/**
 * @defgroup adc_pins Ingressi analogici
 * @brief Pin ADC per la misurazione di tensioni e correnti
 * @{
 */
/** @brief Pin ADC per misura tensione batteria */
#define PIN_ADC_BATT      0  // GPIO0_XTAL_CH0
/** @brief Pin ADC per misura corrente di carica/scarica */
#define PIN_ADC_CURRENT   1 // GPIO1_XTAL_CH1
/** @brief Pin ADC per misura tensione pannello solare */
#define PIN_ADC_SOLAR     2  // GPIO2_ADC1_CH2
/** @brief Pin ADC per misura tensione supercondensatori */
#define PIN_ADC_SUPERCAP  3  // GPIO3_LP_CH3
/** @brief Pin ADC per misura tensione chiave abilitazione sistema */
#define PIN_ADC_KEY      4  // GPIO4_MTMS_CH4 - Segnale abilitazione sistema carica
/** @} */

/**
 * @defgroup ui_pins Interfaccia utente
 * @brief Pin per i pulsanti e display I2C
 * @{
 */
/** @brief Pin per pulsante 1 */
#define PIN_KEY1      5  // GPIO5_MTDI_CH5
/** @brief Pin per pulsante 2 */
#define PIN_KEY2      15  // GPIO15_JTAG
/** @brief Pin per SDA bus I2C (display) */
#define PIN_I2C_SDA   16 // GPIO6_MTCK_CH6
/** @brief Pin per SCL bus I2C (display) */
#define PIN_I2C_SCL   7 // GPIO7_MTDO
/** @brief Pin per LED indicatore stato chiave */
#define PIN_LED_KEY   9 // GPIO9 - LED che si accende con chiave ON
/** @} */

/**
 * @defgroup ui_config Configurazione interfaccia utente
 * @brief Opzioni per abilitare/disabilitare componenti dell'interfaccia utente
 * @{
 */
/** @brief Abilita display LCD e gestione tasti (impostare a false per kit senza LCD/tasti) */
#define ENABLE_LCD_AND_KEYS   true    // Disabilita LCD e tasti per kit headless
/** @} */

/**
 * @defgroup adc_calibration Fattori di conversione ADC
 * @brief Costanti per la conversione dei valori ADC in unità fisiche
 * @{
 */
/** @brief Fattore di conversione per tensione batteria */
#define ADC_VBATT_FACTOR      6.745f   // Calibrato sui partitori reali
/** @brief Fattore di conversione per tensione pannello solare */
#define ADC_VSOLAR_FACTOR     11.0f   // Calibrato sui partitori reali
/** @brief Fattore di conversione per tensione supercondensatori */
#define ADC_VSUPERCAP_FACTOR  7.016f   // Valore ripristinato, identico a quello della batteria
/** @brief Fattore di conversione per tensione chiave abilitazione sistema (ADC4) - STESSO PARTITORE SUPERCAP */
#define ADC_BATTERY_ENABLE_FACTOR 6.7560f  // Stesso partitore dei supercap per segnale abilitazione
#define ADC_VKEY_FACTOR ADC_BATTERY_ENABLE_FACTOR  // Alias per compatibilità
/** @} */

/**
 * @defgroup system_params Parametri sistema
 * @brief Parametri operativi del sistema di carica
 * @{
 */
/** @brief Tensione massima dei supercondensatori in volt - ESTESA PER RANGE I7C COMPLETO */
#define CHARGE_VOLTAGE_MAX    24.0f   // Tensione massima supercondensatori (V) - Range i7c completo 8-24V
/** @brief Corrente massima di carica in ampere */
#define CHARGE_CURRENT_MAX    15.0f   // Corrente massima di carica (A) - Limitata per evitare surriscaldamento
/** @brief Temperatura massima in gradi Celsius */
#define TEMP_MAX              60.0f   // Temperatura massima (°C)
/** @brief Isteresi per il controllo della temperatura in gradi Celsius */
#define TEMP_HYSTERESIS       5.0f    // Isteresi temperatura (°C)
/** @} */

/**
 * @defgroup wifi_config Configurazione rete WiFi
 * @brief Parametri di configurazione per l'Access Point WiFi
 * @{
 */
/** @brief Nome dell'Access Point (SSID) */
#define WIFI_AP_SSID "SonicBoom"
/** @brief Password dell'Access Point */
#define WIFI_AP_PASS "superchargeit"
/** @brief Password per la configurazione dei parametri critici */
#define CONFIG_PASSWORD "sonic2024"
/** @} */

/**
 * @defgroup timing_params Intervalli di tempo
 * @brief Temporizzazioni per i vari task del sistema
 * @{
 */
/** @brief Intervallo di aggiornamento del display in millisecondi */
#define DISPLAY_UPDATE_MS     1000    // Intervallo aggiornamento display (ms)
/** @brief Intervallo di campionamento ADC in millisecondi */
#define ADC_SAMPLE_MS         100     // Intervallo campionamento ADC (ms)
/** @brief Intervallo di lettura della temperatura in millisecondi */
#define TEMP_SAMPLE_MS        2000    // Intervallo lettura temperatura (ms)
/** @brief Intervallo di aggiornamento dell'interfaccia web in millisecondi */
#define WEB_UPDATE_MS         500     // Intervallo aggiornamento web (ms)
/** @} */

/**
 * @defgroup potentiometer_ids Indirizzo potentiometri digitali
 * @brief Identificatori per i potentiometri digitali
 * @{
 */
/** @brief ID potentiometro per calibrazione tensione */
#define POT_CAL_VOLTAGE_ID    0       // Calibrazione tensione
/** @brief ID potentiometro per calibrazione corrente */
#define POT_CAL_CURRENT_ID    1       // Calibrazione corrente
/** @} */

/**
 * @enum SystemState
 * @brief Stati operativi del sistema di carica
 */
enum SystemState {
    STATE_IDLE,         /**< Sistema in standby */
    STATE_CHARGING_BATT, /**< Carica da batteria in corso */
    STATE_CHARGING_SOLAR, /**< Carica da pannello solare in corso */
    STATE_DISCHARGING,  /**< Scarica dei supercondensatori in corso */
    STATE_ERROR,        /**< Errore di sistema */
    STATE_CONFIG        /**< Modalità configurazione */
};

/**
 * @defgroup firmware_info Informazioni sul firmware
 * @brief Informazioni sulla versione e configurazione del firmware
 * @{
 */
/** @brief Versione attuale del firmware */
#define FIRMWARE_VERSION      "1.0.0"
/** @brief Nome dell'applicazione */
#define FIRMWARE_NAME         "Sonic_Boom"
/** @} */

/**
 * @defgroup output_calibration Calibrazione output
 * @brief Parametri per la calibrazione dell'uscita
 * @{
 */
/** @brief Abilita la calibrazione automatica della tensione di uscita */
#define ENABLE_AUTO_CALIBRATION false // Disabilitata per affinamento manuale step
/** @brief Tolleranza per la calibrazione (volt) */
#define CALIBRATION_TOLERANCE 0.3f
/** @brief Numero massimo di iterazioni per la calibrazione */
#define MAX_CALIBRATION_ITERATIONS 5
/** @} */

// === CONFIGURAZIONE ACCESS POINT REFRESH PER AMBIENTE NAUTICO ===
/**
 * @brief Parametri ottimizzati per refresh Access Point in ambiente marino
 * @details Configurazione bilanciata tra stabilità e affidabilità per uso nautico
 */
#define AP_REFRESH_INTERVAL 300000     // 5 minuti refresh normale (senza client) - RIDOTTO SPAM
#define AP_FORCED_RESTART 3600000      // 60 minuti riavvio forzato per stabilità - RIDOTTO SPAM
#define AP_CLIENT_TIMEOUT 300000       // 5 minuti timeout client inattivi
#define AP_MAX_RESTART_FAILURES 3      // Massimo 3 fallimenti consecutivi
#define AP_COOLING_PERIOD 600000       // 10 minuti pausa dopo fallimenti

#endif // CONFIG_H