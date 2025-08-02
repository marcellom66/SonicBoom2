/**
 * @file lcd_display_controller.h
 * @brief Controller per la gestione del display LCD tramite interfaccia seriale
 */

#ifndef LCD_DISPLAY_CONTROLLER_H
#define LCD_DISPLAY_CONTROLLER_H

/**
 * @brief Attiva la retroilluminazione del display
 */
void backlightOnViaSerial();

/**
 * @brief Disattiva la retroilluminazione del display
 */
void backlightOffViaSerial();

#endif // LCD_DISPLAY_CONTROLLER_H 