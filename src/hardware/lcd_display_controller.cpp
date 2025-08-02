/**
 * @file lcd_display_controller.cpp
 * @brief Controller per la gestione del display LCD
 */

#include <Arduino.h>
#include "lcd_display.h"
#include "temp_sensor.h"

extern TempSensor tempSensor;
extern LCDDisplay lcdDisplay;

/**
 * @brief Attiva la retroilluminazione del display
 */
void backlightOnViaSerial() {
    Serial.println("Attivazione retroilluminazione");
    lcdDisplay.backlightOn();
}

/**
 * @brief Disattiva la retroilluminazione del display
 */
void backlightOffViaSerial() {
    Serial.println("Disattivazione retroilluminazione");
    lcdDisplay.backlightOff();
} 