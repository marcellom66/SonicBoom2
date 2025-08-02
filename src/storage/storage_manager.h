/**
 * @file storage_manager.h
 * @brief Gestore della memoria EEPROM per la Lampada WiFi
 * @details Gestisce il salvataggio e il caricamento delle configurazioni
 * persistenti del dispositivo dalla memoria EEPROM
 */

#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include <Arduino.h>
#include <EEPROM.h>
#include <WiFi.h>  // Aggiunta inclusione per WiFi.macAddress()

/**
 * @name Configurazione indirizzi EEPROM
 * @{
 */
/**
 * @def EEPROM_SIZE
 * @brief Dimensione totale EEPROM in byte
 */
#define EEPROM_SIZE 512

/**
 * @def WIFI_SSID_ADDR
 * @brief Indirizzo memoria per SSID WiFi
 */
#define WIFI_SSID_ADDR 0

/**
 * @def WIFI_PASS_ADDR
 * @brief Indirizzo memoria per password WiFi
 */
#define WIFI_PASS_ADDR 40

/**
 * @def WIFI_CONFIG_ADDR
 * @brief Flag configurazione WiFi completata
 */
#define WIFI_CONFIG_ADDR 100

/**
 * @def PAIRED_FLAG_ADDR
 * @brief Flag lampada accoppiata
 */
#define PAIRED_FLAG_ADDR 101

/**
 * @def PAIRING_CONFIG_ADDR
 * @brief Alias per PAIRED_FLAG_ADDR per compatibilità
 */
#define PAIRING_CONFIG_ADDR 101

/**
 * @def PAIR_ID_ADDR
 * @brief Indirizzo ID lampada accoppiata
 */
#define PAIR_ID_ADDR 102

/**
 * @def COLOR_RED_ADDR
 * @brief Componente rossa colore salvato
 */
#define COLOR_RED_ADDR 142

/**
 * @def COLOR_GREEN_ADDR
 * @brief Componente verde colore salvato
 */
#define COLOR_GREEN_ADDR 143

/**
 * @def COLOR_BLUE_ADDR
 * @brief Componente blu colore salvato
 */
#define COLOR_BLUE_ADDR 144

/**
 * @def LAMP_ID_RANDOM_ADDR
 * @brief Indirizzo per valore casuale ID lampada
 */
#define LAMP_ID_RANDOM_ADDR 145

/**
 * @def LAMP_ID_RANDOM_FLAG_ADDR
 * @brief Flag per indicare se è stato generato ID casuale
 */
#define LAMP_ID_RANDOM_FLAG_ADDR 146

/**
 * @def GROUP_NAME_ADDR
 * @brief Indirizzo per il nome del gruppo
 */
#define GROUP_NAME_ADDR 147

/**
 * @def NICKNAMES_START_ADDR
 * @brief Indirizzo iniziale per la zona nickname
 */
#define NICKNAMES_START_ADDR 200

/**
 * @def SUPERCAP_CONFIG_START_ADDR
 * @brief Indirizzo iniziale per configurazione supercondensatori
 */
#define SUPERCAP_CONFIG_START_ADDR 300

/**
 * @def SUPERCAP_MIN_VOLTAGE_ADDR
 * @brief Indirizzo per tensione minima supercap (4 byte float)
 */
#define SUPERCAP_MIN_VOLTAGE_ADDR 300

/**
 * @def SUPERCAP_MAX_VOLTAGE_ADDR
 * @brief Indirizzo per tensione massima supercap (4 byte float)
 */
#define SUPERCAP_MAX_VOLTAGE_ADDR 304

/**
 * @def SUPERCAP_MAX_CURRENT_ADDR
 * @brief Indirizzo per corrente massima supercap (4 byte float)
 */
#define SUPERCAP_MAX_CURRENT_ADDR 308

/**
 * @def SUPERCAP_CAPACITANCE_ADDR
 * @brief Indirizzo per capacità supercap in Farad (4 byte float)
 */
#define SUPERCAP_CAPACITANCE_ADDR 312

/**
 * @def SUPERCAP_CONFIG_VALID_ADDR
 * @brief Flag validità configurazione supercap (1 byte)
 */
#define SUPERCAP_CONFIG_VALID_ADDR 316

/**
 * @def PURCHASE_DATE_ADDR
 * @brief Indirizzo per data di acquisto (10 byte string: dd/mm/yyyy)
 */
#define PURCHASE_DATE_ADDR 317

/**
 * @def PURCHASE_DATE_VALID_ADDR
 * @brief Flag validità data di acquisto (1 byte)
 */
#define PURCHASE_DATE_VALID_ADDR 327
/** @} */

/**
 * @name Costanti per gruppi
 * @{
 */
/**
 * @def DEFAULT_GROUP_NAME
 * @brief Nome gruppo predefinito quando non ne è configurato uno
 */
#define DEFAULT_GROUP_NAME "LampadeWifi"
/** @} */

/**
 * @brief Inizializza il modulo storage
 * @return void
 */
void setupStorage();

/**
 * @name Funzioni per EEPROM
 * @{
 */
/**
 * @brief Legge una stringa dalla memoria EEPROM
 * @param startAddr Indirizzo di partenza in EEPROM
 * @param maxLength Lunghezza massima della stringa da leggere
 * @return String Stringa letta dalla EEPROM
 */
String readStringFromEEPROM(int startAddr, int maxLength);

/**
 * @brief Scrive una stringa nella memoria EEPROM
 * @param startAddr Indirizzo di partenza in EEPROM
 * @param strToWrite Stringa da scrivere
 * @return void
 */
void writeStringToEEPROM(int startAddr, const String &strToWrite);
/** @} */

/**
 * @name Funzioni per gestione WiFi
 * @{
 */
/**
 * @brief Verifica se le credenziali WiFi sono configurate
 * @return true se le credenziali sono configurate, false altrimenti
 */
bool isWiFiConfigured();

/**
 * @brief Salva le credenziali WiFi in EEPROM
 * @param ssid Nome della rete WiFi
 * @param password Password della rete WiFi
 * @return true se il salvataggio è riuscito, false altrimenti
 */
bool saveWiFiCredentials(const String &ssid, const String &password);

/**
 * @brief Recupera le credenziali WiFi dalla EEPROM
 * @param ssid Riferimento dove salvare l'SSID recuperato
 * @param password Riferimento dove salvare la password recuperata
 * @return true se il recupero è riuscito, false altrimenti
 */
bool getWiFiCredentials(String &ssid, String &password);

/**
 * @brief Cancella le credenziali WiFi dalla EEPROM
 * @return void
 */
void clearWiFiCredentials();
/** @} */

/**
 * @name Funzioni per gestione pairing
 * @{
 */
/**
 * @brief Verifica se il pairing è configurato
 * @return true se il pairing è configurato, false altrimenti
 */
bool isPairingConfigured();

/**
 * @brief Salva le informazioni di pairing in EEPROM
 * @param pairedId ID della lampada con cui effettuare il pairing
 * @return true se il salvataggio è riuscito, false altrimenti
 */
bool savePairingInfo(const String &pairedId);

/**
 * @brief Recupera l'ID della lampada accoppiata
 * @return String ID della lampada accoppiata
 */
String getPairedLampId();

/**
 * @brief Rimuove le informazioni di pairing dalla EEPROM
 * @return void
 */
void removePairingInfo();
/** @} */

/**
 * @name Funzioni per gestione ID lampada
 * @{
 */
/**
 * @brief Genera un nuovo ID per la lampada
 * @return String Nuovo ID generato
 */
String generateLampId();

/**
 * @brief Recupera l'ID della lampada corrente
 * @return String ID della lampada
 */
String getLampId();
/** @} */

/**
 * @name Funzioni per gestione gruppi
 * @{
 */
/**
 * @brief Salva il nome del gruppo in EEPROM
 * @param groupName Nome del gruppo da salvare
 * @return true se il salvataggio è riuscito, false altrimenti
 */
bool saveGroupName(const String &groupName);

/**
 * @brief Recupera il nome del gruppo dalla EEPROM
 * @return String Nome del gruppo
 */
String getGroupName();

/**
 * @brief Verifica se è in uso il gruppo predefinito
 * @return true se è in uso il gruppo predefinito, false altrimenti
 */
bool isDefaultGroup();
/** @} */

/**
 * @brief Ripristina le impostazioni di fabbrica
 * @return void
 */
void factoryReset();

/**
 * @struct NicknameEntry
 * @brief Struttura per archiviare un nickname
 */
struct NicknameEntry {
    char lampId[20];              ///< ID della lampada
    char nickname[30];            ///< Nome assegnato alla lampada
};

/**
 * @def MAX_NICKNAMES
 * @brief Numero massimo di nickname memorizzabili
 */
#define MAX_NICKNAMES 10

/**
 * @name Funzioni per gestione nickname
 * @{
 */
/**
 * @brief Salva il nickname di una lampada
 * @param lampId ID della lampada
 * @param nickname Nickname da assegnare
 * @return true se il salvataggio è riuscito, false altrimenti
 */
bool saveLampNickname(const String &lampId, const String &nickname);

/**
 * @brief Recupera il nickname di una lampada
 * @param lampId ID della lampada
 * @return String Nickname della lampada o stringa vuota se non trovato
 */
String getLampNickname(const String &lampId);

/**
 * @brief Cancella tutti i nickname salvati
 * @return void
 */
void clearAllNicknames();
/** @} */

/**
 * @name Funzioni per gestione configurazione supercondensatori
 * @{
 */

/**
 * @brief Struttura per i parametri di configurazione supercondensatori
 */
struct SupercapConfig {
    float min_voltage;      ///< Tensione minima di riattivazione (V)
    float max_voltage;      ///< Tensione massima di carica (V)
    float max_current;      ///< Corrente massima di carica (A)
    float capacitance;      ///< Capacità totale supercap (F)
};

/**
 * @brief Verifica se la configurazione supercap è valida
 * @return true se configurata, false altrimenti
 */
bool isSupercapConfigured();

/**
 * @brief Salva la configurazione supercap in EEPROM
 * @param config Struttura con i parametri da salvare
 * @return true se il salvataggio è riuscito, false altrimenti
 */
bool saveSupercapConfig(const SupercapConfig &config);

/**
 * @brief Recupera la configurazione supercap dalla EEPROM
 * @param config Riferimento dove salvare la configurazione recuperata
 * @return true se il recupero è riuscito, false altrimenti
 */
bool getSupercapConfig(SupercapConfig &config);

/**
 * @brief Ottiene la configurazione supercap con valori di default se non configurata
 * @return SupercapConfig Configurazione supercap (default se non salvata)
 */
SupercapConfig getSupercapConfigWithDefaults();

/**
 * @brief Cancella la configurazione supercap dalla EEPROM
 * @return void
 */
void clearSupercapConfig();
/** @} */

/**
 * @name Funzioni per gestione data di acquisto
 * @{
 */

/**
 * @brief Verifica se la data di acquisto è configurata
 * @return true se configurata, false altrimenti
 */
bool isPurchaseDateConfigured();

/**
 * @brief Salva la data di acquisto in EEPROM
 * @param purchaseDate Data di acquisto nel formato yyyy-mm-dd (HTML)
 * @return true se il salvataggio è riuscito, false altrimenti
 */
bool savePurchaseDate(const String &purchaseDate);

/**
 * @brief Recupera la data di acquisto dalla EEPROM
 * @return String Data di acquisto nel formato yyyy-mm-dd (HTML) o stringa vuota se non configurata
 */
String getPurchaseDate();

/**
 * @brief Cancella la data di acquisto dalla EEPROM
 * @return void
 */
void clearPurchaseDate();
/** @} */

#endif // STORAGE_MANAGER_H 