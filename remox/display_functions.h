#ifndef DISPLAY_FUNCTIONS_H
#define DISPLAY_FUNCTIONS_H

#include <SSD1306Ascii.h>
#include <SSD1306AsciiAvrI2c.h>

// Forward declaration of the OLED display object
extern SSD1306AsciiAvrI2c oled;

/**
 * Display text stored in Flash memory (F() macros)
 * 
 * @param message Text message stored in program memory
 * @param y Y position on display
 * @param font Font to use
 * @param charWidth Width of each character in pixels
 * @param align Alignment ("l" for left, "c" for center, "r" for right)
 */
void DisplayText(const __FlashStringHelper* message, uint8_t y, const uint8_t* font, uint8_t charWidth, const char* align);

/**
 * Display text stored in RAM
 * 
 * @param message Text message stored in RAM
 * @param y Y position on display
 * @param font Font to use
 * @param charWidth Width of each character in pixels
 * @param align Alignment ("l" for left, "c" for center, "r" for right)
 */
void DisplayTextRam(const char* message, uint8_t y, const uint8_t* font, uint8_t charWidth, const char* align);

/**
 * Clear a specific line on the OLED display
 * 
 * @param y Y position of the line to clear
 */
void clearLine(uint8_t y);

/**
 * Show the receiver UI on the OLED display
 */
void showReceiverUI();

/**
 * Render the transmitter UI on the OLED display
 */
void renderTransmitterUI();

/**
 * Initialize display with intro animation
 */
void introSequence();

#endif // DISPLAY_FUNCTIONS_H