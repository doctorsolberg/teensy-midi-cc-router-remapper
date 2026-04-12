#ifndef LED_H
#define LED_H

#include "config.h"

// Set LED state based on config load result
void setLEDState(ConfigStatus status);

// Blink (tableIndex+1) times to indicate the active table (table_0 → 1 blink, etc.)
void pulseTable(uint8_t tableIndex);

// Call every loop iteration — non-blocking blink update
void updateLED();

#endif
