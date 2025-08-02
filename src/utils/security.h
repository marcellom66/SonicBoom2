/**
 * @file security.h
 * @brief Funzionalità di sicurezza per la Lampada WiFi
 * @details Implementa meccanismi di sicurezza per la validazione delle credenziali,
 * protezione delle connessioni e crittografia dei dati sensibili
 */

#ifndef SECURITY_H
#define SECURITY_H

#include <Arduino.h>

/**
 * @brief Verifica la validità delle credenziali WiFi
 * 
 * @param ssid SSID della rete WiFi da validare
 * @param password Password della rete WiFi da validare
 * @return true se le credenziali sono valide, false altrimenti
 */
bool validateCredentials(const String& ssid, const String& password);

/**
 * @brief Configura e applica misure di sicurezza per la connessione WiFi
 * 
 * @details Imposta parametri di sicurezza come WPA2 e configura eventuali
 * misure aggiuntive per proteggere la connessione da attacchi
 * @return void
 */
void secureWiFiConnection();

/**
 * @brief Genera un hash sicuro per una stringa di input
 * 
 * @param input Stringa da trasformare in hash
 * @return String Valore hash calcolato in formato esadecimale
 */
String hashString(const String& input);

#endif // SECURITY_H 