#include "system_info.h"
#include <esp_wifi.h>
#include <esp_sleep.h>
#include <rom/rtc.h>
#include <esp_system.h>

// Costanti di sistema
#define FIRMWARE_VERSION "1.1.0"
#define DEVICE_NAME "LampadaRGB"

// Variabili per il calcolo dell'utilizzo CPU
static uint32_t previousTime = 0;
static uint32_t previousCycles = 0;
static float cpuUsage = 0.0;

String getFirmwareVersion() {
    return FIRMWARE_VERSION;
}

String getDeviceId() {
    // Usa la funzione di Arduino per ottenere il MAC
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char id[13];
    sprintf(id, "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return String(id);
}

String getMacAddress() {
    // Usa la funzione di Arduino per ottenere il MAC
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char macStr[18];
    sprintf(macStr, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return String(macStr);
}

String getIpAddress() {
    if (WiFi.status() == WL_CONNECTED) {
        return WiFi.localIP().toString();
    } else {
        return "Non connesso";
    }
}

String getChipInfo() {
    esp_chip_info_t info;
    esp_chip_info(&info);
    
    String chipModel;
    switch (info.model) {
        case CHIP_ESP32:
            chipModel = "ESP32";
            break;
        case CHIP_ESP32S2:
            chipModel = "ESP32-S2";
            break;
        case CHIP_ESP32S3:
            chipModel = "ESP32-S3";
            break;
        case CHIP_ESP32C3:
            chipModel = "ESP32-C3";
            break;
        case CHIP_ESP32C6:
            chipModel = "ESP32-C6";
            break;
        case CHIP_ESP32H2:
            chipModel = "ESP32-H2";
            break;
        default:
            chipModel = "Sconosciuto";
    }
    
    char buffer[256];
    sprintf(buffer, "%s, %d core, WiFi%s%s, Rev. %d, Flash %dMB",
            chipModel.c_str(),
            info.cores,
            (info.features & CHIP_FEATURE_BT) ? "/BT" : "",
            (info.features & CHIP_FEATURE_BLE) ? "/BLE" : "",
            info.revision,
            ESP.getFlashChipSize() / (1024 * 1024)); // Uso ESP.getFlashChipSize() invece di spi_flash_get_chip_size()
            
    return String(buffer);
}

String getFreeHeap() {
    char buffer[64];
    sprintf(buffer, "Heap: %d KB liberi (%d KB totali)", 
            esp_get_free_heap_size() / 1024, 
            ESP.getHeapSize() / 1024);
    return String(buffer);
}

float getCpuUsage() {
    // Calcola l'utilizzo CPU basato sul tempo di esecuzione
    uint32_t currentTime = millis();
    uint32_t idleCycles = 0;
    
    // Legge i cicli di idle di FreeRTOS
    idleCycles = xTaskGetIdleRunTimeCounter();
    
    if (previousTime > 0 && currentTime > previousTime) {
        uint32_t totalCycles = 8000 * (currentTime - previousTime); // 8MHz tipici per ESP32-C6
        uint32_t deltaIdleCycles = idleCycles - previousCycles;
        
        // Calcola la percentuale di utilizzo
        cpuUsage = 100.0 * (1.0 - ((float)deltaIdleCycles / (float)totalCycles));
        
        // Limita il range tra 0 e 100
        cpuUsage = (cpuUsage < 0.0) ? 0.0 : cpuUsage;
        cpuUsage = (cpuUsage > 100.0) ? 100.0 : cpuUsage;
    }
    
    previousTime = currentTime;
    previousCycles = idleCycles;
    
    return cpuUsage;
}

String getUptime() {
    unsigned long uptime = millis() / 1000; // in secondi
    
    int days = uptime / (24 * 3600);
    uptime = uptime % (24 * 3600);
    int hours = uptime / 3600;
    uptime %= 3600;
    int minutes = uptime / 60;
    int seconds = uptime % 60;
    
    char buffer[64];
    sprintf(buffer, "%d giorni, %02d:%02d:%02d", days, hours, minutes, seconds);
    return String(buffer);
}

float getChipTemperature() {
    // Implementazione alternativa che usa temperatureRead() disponibile in ESP-IDF
    #if CONFIG_IDF_TARGET_ESP32C6 || CONFIG_IDF_TARGET_ESP32
    // Per ESP32 e ESP32-C6, usiamo la funzione di Arduino
    return (float)temperatureRead();
    #else
    // Per altri chip, ritorna un valore di default (non tutti i chip hanno sensori di temperatura integrati)
    return 0.0;
    #endif
}

String generateSystemInfoHtml() {
    String html = 
    "<!DOCTYPE html>"
    "<html lang='it'>"
    "<head>"
        "<meta charset='UTF-8'>"
        "<meta name='viewport' content='width=device-width, initial-scale=1.0'>"
        "<title>Informazioni di Sistema - " + String(DEVICE_NAME) + "</title>"
        "<style>"
            "body { font-family: Arial, sans-serif; margin: 0; padding: 20px; color: #333; background-color: #f9f9f9; }"
            ".container { max-width: 800px; margin: 0 auto; background-color: #fff; border-radius: 10px; box-shadow: 0 2px 10px rgba(0,0,0,0.1); padding: 20px; }"
            "h1 { color: #2196F3; text-align: center; margin-bottom: 30px; }"
            "table { width: 100%; border-collapse: collapse; margin-bottom: 20px; }"
            "th, td { padding: 12px 15px; text-align: left; border-bottom: 1px solid #ddd; }"
            "th { background-color: #f2f2f2; width: 40%; }"
            "tr:hover { background-color: #f5f5f5; }"
            ".footer { text-align: center; margin-top: 20px; font-size: 0.8em; color: #777; }"
            ".btn { display: inline-block; background-color: #2196F3; color: white; padding: 10px 15px; text-decoration: none; border-radius: 4px; margin-top: 10px; }"
            ".btn:hover { background-color: #0b7dda; }"
            "@media (max-width: 600px) {"
                "table, th, td { font-size: 14px; }"
                "th, td { padding: 8px 10px; }"
            "}"
        "</style>"
    "</head>"
    "<body>"
        "<div class='container'>"
            "<h1>" + String(DEVICE_NAME) + " - Informazioni Sistema</h1>"
            "<table>"
                "<tr><th>Dispositivo</th><td>" + String(DEVICE_NAME) + "</td></tr>"
                "<tr><th>ID</th><td>" + getDeviceId() + "</td></tr>"
                "<tr><th>Firmware</th><td>v" + getFirmwareVersion() + "</td></tr>"
                "<tr><th>MAC Address</th><td>" + getMacAddress() + "</td></tr>"
                "<tr><th>Indirizzo IP</th><td>" + getIpAddress() + "</td></tr>"
                "<tr><th>Chip</th><td>" + getChipInfo() + "</td></tr>"
                "<tr><th>Memoria</th><td>" + getFreeHeap() + "</td></tr>"
                "<tr><th>Utilizzo CPU</th><td>" + String(getCpuUsage(), 1) + "%</td></tr>"
                "<tr><th>Temperatura</th><td>" + String(getChipTemperature(), 1) + " °C</td></tr>"
                "<tr><th>Tempo attività</th><td>" + getUptime() + "</td></tr>"
            "</table>"
            "<div style='text-align: center;'>"
                "<a href='/' class='btn'>Torna alla Home</a> "
                "<a href='/info' class='btn'>Aggiorna</a>"
            "</div>"
            "<div class='footer'>&copy; " + String(DEVICE_NAME) + " " + String(FIRMWARE_VERSION) + "</div>"
        "</div>"
    "</body>"
    "</html>";
    
    return html;
}
