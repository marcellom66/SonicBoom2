/**
 * storage_manager.cpp
 * Implementazione del gestore della memoria EEPROM
 */

#include "storage_manager.h"
#include "../utils/debug_utils.h"
#include <EEPROM.h>

// Stringa per memorizzare l'ID della lampada
String myLampId = "";

// Variabile statica per il caching del nome del gruppo
static String cachedGroupName = "";
static bool groupNameCached = false;

/**
 * Inizializza il modulo storage
 */
void setupStorage() {
    // Inizializzazione EEPROM
    EEPROM.begin(EEPROM_SIZE);
}

/**
 * Legge una stringa dalla memoria EEPROM
 * 
 * @param startAddr Indirizzo iniziale in EEPROM
 * @param maxLength Lunghezza massima da leggere
 * @return Stringa letta
 */
String readStringFromEEPROM(int startAddr, int maxLength) {
    char data[maxLength + 1];
    for (int i = 0; i < maxLength; i++) {
        data[i] = EEPROM.read(startAddr + i);
    }
    data[maxLength] = '\0';
    return String(data);
}

/**
 * Scrive una stringa nella memoria EEPROM
 * 
 * @param startAddr   Indirizzo iniziale in EEPROM
 * @param strToWrite  Stringa da scrivere
 */
void writeStringToEEPROM(int startAddr, const String &strToWrite) {
    int length = strToWrite.length();
    for (int i = 0; i < length; i++) {
        EEPROM.write(startAddr + i, strToWrite[i]);
    }
    EEPROM.write(startAddr + length, '\0');
    EEPROM.commit();
}

/**
 * Verifica se le credenziali WiFi sono state configurate
 * 
 * @return true se configurate, false altrimenti
 */
bool isWiFiConfigured() {
    return (EEPROM.read(WIFI_CONFIG_ADDR) == 1);
}

/**
 * Salva le credenziali WiFi in EEPROM
 * 
 * @param ssid     SSID della rete WiFi
 * @param password Password della rete WiFi
 * @return true se salvato con successo
 */
bool saveWiFiCredentials(const String &ssid, const String &password) {
    // Salva SSID e password
    writeStringToEEPROM(WIFI_SSID_ADDR, ssid);
    writeStringToEEPROM(WIFI_PASS_ADDR, password);
    
    // Imposta flag di configurazione
    EEPROM.write(WIFI_CONFIG_ADDR, 1);
    EEPROM.commit();
    
    return true;
}

/**
 * Ottiene le credenziali WiFi salvate in EEPROM
 * 
 * @param ssid     Riferimento per salvare SSID
 * @param password Riferimento per salvare password
 * @return true se recuperate con successo
 */
bool getWiFiCredentials(String &ssid, String &password) {
    if (!isWiFiConfigured()) {
        return false;
    }
    
    ssid = readStringFromEEPROM(WIFI_SSID_ADDR, 40);
    password = readStringFromEEPROM(WIFI_PASS_ADDR, 40);
    
    return true;
}

/**
 * Verifica se è configurato un accoppiamento
 * 
 * @return true se accoppiata, false altrimenti
 */
bool isPairingConfigured() {
    return (EEPROM.read(PAIRED_FLAG_ADDR) == 1);
}

/**
 * Salva informazioni sull'accoppiamento
 * 
 * @param pairedId ID della lampada accoppiata
 * @return true se salvato con successo
 */
bool savePairingInfo(const String &pairedId) {
    // Salva ID lampada accoppiata
    writeStringToEEPROM(PAIR_ID_ADDR, pairedId);
    
    // Imposta flag di accoppiamento
    EEPROM.write(PAIRED_FLAG_ADDR, 1);
    EEPROM.commit();
    
    STORAGE_DEBUG_INFO("Accoppiamento salvato con ID: " + pairedId);
    
    return true;
}

/**
 * Ottiene l'ID della lampada accoppiata
 * 
 * @return ID della lampada accoppiata o stringa vuota
 */
String getPairedLampId() {
    if (!isPairingConfigured()) {
        return "";
    }
    
    return readStringFromEEPROM(PAIR_ID_ADDR, 40);
}

/**
 * Rimuove le informazioni di accoppiamento
 */
void removePairingInfo() {
    // Resetta flag di accoppiamento
    EEPROM.write(PAIRED_FLAG_ADDR, 0);
    EEPROM.commit();
    
    STORAGE_DEBUG_INFO("Accoppiamento rimosso");
}

/**
 * Genera un ID univoco per la lampada
 * 
 * @return ID generato
 */
String generateLampId() {
    // Se l'ID è già stato generato, recuperalo
    if (myLampId.length() > 0) {
        return myLampId;
    }
    
    // Verifica se c'è già un ID generato
    if (EEPROM.read(LAMP_ID_RANDOM_FLAG_ADDR) == 1) {
        // Recupera l'ID salvato
        byte randomValue = EEPROM.read(LAMP_ID_RANDOM_ADDR);
        String mac = WiFi.macAddress();
        mac.replace(":", "");
        myLampId = "LMP" + mac.substring(6) + String(randomValue, HEX);
    } else {
        // Genera nuovo ID basato su MAC + numero casuale
        byte randomValue = random(0, 255);
        EEPROM.write(LAMP_ID_RANDOM_ADDR, randomValue);
        EEPROM.write(LAMP_ID_RANDOM_FLAG_ADDR, 1);
        EEPROM.commit();
        
        String mac = WiFi.macAddress();
        mac.replace(":", "");
        myLampId = "LMP" + mac.substring(6) + String(randomValue, HEX);
    }
    
    STORAGE_DEBUG_INFO("ID Lampada generato: " + myLampId);
    
    return myLampId;
}

/**
 * Ottiene l'ID della lampada
 * 
 * @return ID della lampada
 */
String getLampId() {
    if (myLampId.length() == 0) {
        return generateLampId();
    }
    return myLampId;
}

/**
 * Cancella le credenziali WiFi e imposta il flag di configurazione a 0
 */
void clearWiFiCredentials() {
    // Scrive stringhe vuote nelle posizioni delle credenziali
    writeStringToEEPROM(WIFI_SSID_ADDR, "");
    writeStringToEEPROM(WIFI_PASS_ADDR, "");
    
    // Imposta il flag a 0 (non configurato)
    EEPROM.write(WIFI_CONFIG_ADDR, 0);
    EEPROM.commit();
    
    STORAGE_DEBUG_INFO("WiFi: Credenziali cancellate");
}

/**
 * Factory reset - Cancella tutte le configurazioni
 */
void factoryReset() {
    // Reset WiFi e flag
    EEPROM.write(WIFI_CONFIG_ADDR, 0);
    
    // Reset accoppiamento e flag
    EEPROM.write(PAIRING_CONFIG_ADDR, 0);
    
    // Reset nome gruppo (ripristina default)
    writeStringToEEPROM(GROUP_NAME_ADDR, DEFAULT_GROUP_NAME);
    
    // Cancella i nickname
    clearAllNicknames();
    
    // Commit delle modifiche
    EEPROM.commit();
    
    STORAGE_DEBUG_INFO("Factory reset eseguito");
}

/**
 * Salva il nome del gruppo in EEPROM
 * 
 * @param groupName Nome del gruppo
 * @return true se salvato con successo
 */
bool saveGroupName(const String &groupName) {
    writeStringToEEPROM(GROUP_NAME_ADDR, groupName);
    
    // Invalida la cache quando viene salvato un nuovo nome
    groupNameCached = false;
    
    STORAGE_DEBUG_INFO("Gruppo salvato: " + groupName);
    
    return true;
}

/**
 * Recupera il nome del gruppo dalla EEPROM
 * 
 * @return Nome del gruppo o il gruppo predefinito se non configurato
 */
String getGroupName() {
    // Se il nome del gruppo è già in cache, restituiscilo
    if (groupNameCached) {
        return cachedGroupName;
    }

    String groupName = readStringFromEEPROM(GROUP_NAME_ADDR, 30);  // massimo 30 caratteri per il nome del gruppo
    
    // Verifica che il nome del gruppo sia valido (caratteri stampabili ASCII)
    if (groupName.length() > 0) {
        bool validName = true;
        
        // Controlla se ci sono caratteri non validi
        for (unsigned int i = 0; i < groupName.length(); i++) {
            // Accetta solo caratteri stampabili ASCII (32-126)
            if (groupName[i] < 32 || groupName[i] > 126) {
                validName = false;
                break;
            }
        }
        
        // Se il nome è valido, salvalo in cache e restituiscilo
        if (validName) {
            cachedGroupName = groupName;
            groupNameCached = true;
            return groupName;
        }
    }
    
    // Se non c'è un gruppo configurato o non è valido, usa il gruppo predefinito
    STORAGE_DEBUG_INFO("Storage: Utilizzo gruppo predefinito: " + String(DEFAULT_GROUP_NAME));
    cachedGroupName = DEFAULT_GROUP_NAME;
    groupNameCached = true;
    return DEFAULT_GROUP_NAME;
}

/**
 * Verifica se il gruppo attuale è quello predefinito
 * 
 * @return true se è il gruppo predefinito, false se è stato configurato un gruppo specifico
 */
bool isDefaultGroup() {
    String storedGroup = readStringFromEEPROM(GROUP_NAME_ADDR, 30);
    
    // Verifica che il nome del gruppo sia valido
    if (storedGroup.length() > 0) {
        bool validName = true;
        
        // Controlla se ci sono caratteri non validi
        for (unsigned int i = 0; i < storedGroup.length(); i++) {
            if (storedGroup[i] < 32 || storedGroup[i] > 126) {
                validName = false;
                break;
            }
        }
        
        // Se il nome è valido e non è vuoto, non siamo nel gruppo predefinito
        if (validName) {
            return false;
        }
    }
    
    // Se non c'è un gruppo configurato o non è valido, siamo nel gruppo predefinito
    return true;
}

/**
 * Salva il nickname di una lampada in EEPROM
 * 
 * @param lampId    ID della lampada
 * @param nickname  Nome da assegnare alla lampada
 * @return true se il salvataggio è riuscito
 */
bool saveLampNickname(const String &lampId, const String &nickname) {
    // Verifica prima se esiste già un nickname per questo ID
    int existingIndex = -1;
    
    for (int i = 0; i < MAX_NICKNAMES; i++) {
        int entryAddr = NICKNAMES_START_ADDR + (i * sizeof(NicknameEntry));
        NicknameEntry entry;
        
        // Leggi l'entry corrente
        EEPROM.get(entryAddr, entry);
        
        // Verifica se questa entry contiene l'ID cercato
        if (strcmp(entry.lampId, lampId.c_str()) == 0) {
            existingIndex = i;
            break;
        }
        
        // Se troviamo un entry vuota, possiamo usarla per un nuovo ID
        if (strlen(entry.lampId) == 0 && existingIndex == -1) {
            existingIndex = i;
        }
    }
    
    // Se non abbiamo trovato l'ID e non c'è spazio libero, fallisce
    if (existingIndex == -1) {
        return false;
    }
    
    // Crea una nuova entry
    NicknameEntry newEntry;
    strncpy(newEntry.lampId, lampId.c_str(), sizeof(newEntry.lampId) - 1);
    newEntry.lampId[sizeof(newEntry.lampId) - 1] = '\0';  // Assicura terminazione
    
    strncpy(newEntry.nickname, nickname.c_str(), sizeof(newEntry.nickname) - 1);
    newEntry.nickname[sizeof(newEntry.nickname) - 1] = '\0';  // Assicura terminazione
    
    // Salva la nuova entry
    int entryAddr = NICKNAMES_START_ADDR + (existingIndex * sizeof(NicknameEntry));
    EEPROM.put(entryAddr, newEntry);
    EEPROM.commit();
    
    STORAGE_DEBUG_INFO("Nickname '" + nickname + "' salvato per la lampada " + lampId);
    
    return true;
}

/**
 * Ottiene il nickname di una lampada dalla EEPROM
 * 
 * @param lampId  ID della lampada
 * @return Il nickname se trovato, stringa vuota altrimenti
 */
String getLampNickname(const String &lampId) {
    // Cerca il nickname nelle entry
    for (int i = 0; i < MAX_NICKNAMES; i++) {
        int entryAddr = NICKNAMES_START_ADDR + (i * sizeof(NicknameEntry));
        NicknameEntry entry;
        
        // Leggi l'entry corrente
        EEPROM.get(entryAddr, entry);
        
        // Verifica se questa entry contiene l'ID cercato
        if (strcmp(entry.lampId, lampId.c_str()) == 0) {
            return String(entry.nickname);
        }
    }
    
    // Nickname non trovato
    return "";
}

/**
 * Cancella tutti i nickname salvati
 */
void clearAllNicknames() {
    for (int i = 0; i < MAX_NICKNAMES; i++) {
        int entryAddr = NICKNAMES_START_ADDR + (i * sizeof(NicknameEntry));
        NicknameEntry emptyEntry = { {0}, {0} };
        EEPROM.put(entryAddr, emptyEntry);
    }
    EEPROM.commit();
    STORAGE_DEBUG_INFO("Tutti i nickname sono stati cancellati");
}

// === GESTIONE CONFIGURAZIONE SUPERCONDENSATORI ===

/**
 * @brief Verifica se la configurazione supercap è valida
 * @return true se configurata, false altrimenti
 */
bool isSupercapConfigured() {
    return (EEPROM.read(SUPERCAP_CONFIG_VALID_ADDR) == 1);
}

/**
 * @brief Salva la configurazione supercap in EEPROM
 * @param config Struttura con i parametri da salvare
 * @return true se il salvataggio è riuscito, false altrimenti
 */
bool saveSupercapConfig(const SupercapConfig &config) {
    // Validazione parametri
    if (config.min_voltage < 0.0f || config.min_voltage > 20.0f ||
        config.max_voltage < 0.0f || config.max_voltage > 20.0f ||
        config.max_current < 0.0f || config.max_current > 50.0f ||
        config.capacitance < 0.0f || config.capacitance > 10000.0f ||
        config.min_voltage >= config.max_voltage) {
        STORAGE_DEBUG_INFO("ERRORE: Parametri supercap non validi");
        return false;
    }
    
    // Salva i parametri come byte array (float = 4 byte)
    EEPROM.put(SUPERCAP_MIN_VOLTAGE_ADDR, config.min_voltage);
    EEPROM.put(SUPERCAP_MAX_VOLTAGE_ADDR, config.max_voltage);
    EEPROM.put(SUPERCAP_MAX_CURRENT_ADDR, config.max_current);
    EEPROM.put(SUPERCAP_CAPACITANCE_ADDR, config.capacitance);
    
    // Imposta flag di validità
    EEPROM.write(SUPERCAP_CONFIG_VALID_ADDR, 1);
    EEPROM.commit();
    
    STORAGE_DEBUG_INFO("Configurazione supercap salvata:");
    STORAGE_DEBUG_INFO("  Min: " + String(config.min_voltage, 2) + "V");
    STORAGE_DEBUG_INFO("  Max: " + String(config.max_voltage, 2) + "V");
    STORAGE_DEBUG_INFO("  Corrente: " + String(config.max_current, 1) + "A");
    STORAGE_DEBUG_INFO("  Capacità: " + String(config.capacitance, 0) + "F");
    
    return true;
}

/**
 * @brief Recupera la configurazione supercap dalla EEPROM
 * @param config Riferimento dove salvare la configurazione recuperata
 * @return true se il recupero è riuscito, false altrimenti
 */
bool getSupercapConfig(SupercapConfig &config) {
    if (!isSupercapConfigured()) {
        return false;
    }
    
    // Legge i parametri dalla EEPROM
    EEPROM.get(SUPERCAP_MIN_VOLTAGE_ADDR, config.min_voltage);
    EEPROM.get(SUPERCAP_MAX_VOLTAGE_ADDR, config.max_voltage);
    EEPROM.get(SUPERCAP_MAX_CURRENT_ADDR, config.max_current);
    EEPROM.get(SUPERCAP_CAPACITANCE_ADDR, config.capacitance);
    
    // Validazione dei dati letti
    if (config.min_voltage < 0.0f || config.min_voltage > 20.0f ||
        config.max_voltage < 0.0f || config.max_voltage > 20.0f ||
        config.max_current < 0.0f || config.max_current > 50.0f ||
        config.capacitance < 0.0f || config.capacitance > 10000.0f ||
        config.min_voltage >= config.max_voltage) {
        STORAGE_DEBUG_INFO("ERRORE: Dati supercap corrotti in EEPROM");
        return false;
    }
    
    return true;
}

/**
 * @brief Ottiene la configurazione supercap con valori di default se non configurata
 * @return SupercapConfig Configurazione supercap (default se non salvata)
 */
SupercapConfig getSupercapConfigWithDefaults() {
    SupercapConfig config;
    
    if (getSupercapConfig(config)) {
        // Configurazione trovata in EEPROM
        return config;
    }
    
    // Valori di default basati su supercap tipici 3200-5000F
    config.min_voltage = 13.5f;    // Tensione di riattivazione (V)
    config.max_voltage = 14.8f;    // Tensione massima di carica (V) - VOLTAGE MARGINING +300mV per superare diodo danneggiato
    config.max_current = 5.0f;     // Corrente massima di carica (A)
    config.capacitance = 3300.0f;  // Capacità tipica (F) - Valore più realistico
    
    STORAGE_DEBUG_INFO("Usando configurazione supercap di default");
    return config;
}

/**
 * @brief Cancella la configurazione supercap dalla EEPROM
 * @return void
 */
void clearSupercapConfig() {
    // Reset flag di validità
    EEPROM.write(SUPERCAP_CONFIG_VALID_ADDR, 0);
    EEPROM.commit();
    
    STORAGE_DEBUG_INFO("Configurazione supercap cancellata");
}

/**
 * @brief Verifica se la data di acquisto è configurata
 * @return true se configurata, false altrimenti
 */
bool isPurchaseDateConfigured() {
    return (EEPROM.read(PURCHASE_DATE_VALID_ADDR) == 1);
}

/**
 * @brief Salva la data di acquisto in EEPROM
 * @param purchaseDate Data di acquisto nel formato yyyy-mm-dd (formato HTML)
 * @return true se il salvataggio è riuscito, false altrimenti
 */
bool savePurchaseDate(const String &purchaseDate) {
    // Validazione semplificata: formato yyyy-mm-dd o stringa vuota
    if (purchaseDate.length() == 0) {
        // Data vuota: cancella
        EEPROM.write(PURCHASE_DATE_VALID_ADDR, 0);
        EEPROM.commit();
        STORAGE_DEBUG_INFO("Data di acquisto cancellata");
        return true;
    }
    
    // Validazione formato data (yyyy-mm-dd)
    if (purchaseDate.length() != 10 || purchaseDate.charAt(4) != '-' || purchaseDate.charAt(7) != '-') {
        STORAGE_DEBUG_INFO("ERRORE: Formato data non valido: " + purchaseDate);
        return false;
    }
    
    // Salva la data di acquisto
    writeStringToEEPROM(PURCHASE_DATE_ADDR, purchaseDate);
    
    // Imposta flag di validità
    EEPROM.write(PURCHASE_DATE_VALID_ADDR, 1);
    EEPROM.commit();
    
    STORAGE_DEBUG_INFO("Data di acquisto salvata: " + purchaseDate);
    return true;
}

/**
 * @brief Recupera la data di acquisto dalla EEPROM
 * @return String Data di acquisto nel formato dd/mm/yyyy o stringa vuota se non configurata
 */
String getPurchaseDate() {
    if (!isPurchaseDateConfigured()) {
        return "";
    }
    
    String purchaseDate = readStringFromEEPROM(PURCHASE_DATE_ADDR, 10);
    
    // Validazione formato semplificata (yyyy-mm-dd)
    if (purchaseDate.length() != 10 || purchaseDate.charAt(4) != '-' || purchaseDate.charAt(7) != '-') {
        STORAGE_DEBUG_INFO("ERRORE: Data corrotta in EEPROM: " + purchaseDate);
        return "";
    }
    
    return purchaseDate;
}

/**
 * @brief Cancella la data di acquisto dalla EEPROM
 * @return void
 */
void clearPurchaseDate() {
    // Cancella il flag di validità
    EEPROM.write(PURCHASE_DATE_VALID_ADDR, 0);
    
    // Azzera la data
    for (int i = 0; i < 10; i++) {
        EEPROM.write(PURCHASE_DATE_ADDR + i, 0);
    }
    
    EEPROM.commit();
    
    STORAGE_DEBUG_INFO("Data di acquisto cancellata");
} 