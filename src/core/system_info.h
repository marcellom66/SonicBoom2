/**
 * @file system_info.h
 * @brief Modulo per la raccolta e visualizzazione delle informazioni di sistema
 * @details Fornisce funzioni per recuperare e visualizzare informazioni sul dispositivo,
 * inclusi dettagli hardware, configurazione di rete e stato del sistema
 */

#ifndef SYSTEM_INFO_H
#define SYSTEM_INFO_H

#include <Arduino.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_system.h>
#include <esp_chip_info.h>

/**
 * @brief Ottiene la versione del firmware
 * @return String Stringa contenente la versione del firmware
 */
String getFirmwareVersion();

/**
 * @brief Ottiene l'identificativo univoco della lampada
 * @return String Stringa contenente l'ID della lampada
 */
String getDeviceId();

/**
 * @brief Ottiene l'indirizzo MAC del dispositivo
 * @return String Stringa contenente l'indirizzo MAC in formato XX:XX:XX:XX:XX:XX
 */
String getMacAddress();

/**
 * @brief Ottiene l'indirizzo IP del dispositivo
 * @return String Stringa contenente l'indirizzo IP in formato xxx.xxx.xxx.xxx
 */
String getIpAddress();

/**
 * @brief Ottiene informazioni dettagliate sul chip ESP32
 * @return String Stringa contenente le informazioni sul modello, numero di core e frequenza del chip
 */
String getChipInfo();

/**
 * @brief Ottiene informazioni sulla memoria libera
 * @return String Stringa contenente la quantità di memoria heap libera in byte
 */
String getFreeHeap();

/**
 * @brief Ottiene informazioni sul carico di CPU
 * @return float Percentuale di utilizzo della CPU (0-100%)
 */
float getCpuUsage();

/**
 * @brief Ottiene il tempo di funzionamento del dispositivo dall'ultimo riavvio
 * @return String Stringa formattata con il tempo di funzionamento (formato: giorni, ore, minuti, secondi)
 */
String getUptime();

/**
 * @brief Ottiene la temperatura attuale del chip
 * @return float Temperatura in gradi Celsius
 * @note La precisione dipende dal sensore di temperatura interno del chip
 */
float getChipTemperature();

/**
 * @brief Genera una pagina HTML completa con tutte le informazioni di sistema
 * @return String Stringa HTML formattata contenente tutte le informazioni di sistema
 */
String generateSystemInfoHtml();

#endif // SYSTEM_INFO_H
