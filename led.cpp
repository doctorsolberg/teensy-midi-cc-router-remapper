#include "led.h"

enum LEDMode {
    LED_OFF,         // Normal operation
    LED_SLOW_BLINK,  // No SD card or file not found (500ms)
    LED_FAST_BLINK,  // Parse or validation error (100ms)
    LED_PULSE        // Table switch indication: N blinks
};

static const uint32_t PULSE_ON_MS  = 150;
static const uint32_t PULSE_OFF_MS = 100;

static LEDMode ledMode         = LED_OFF;
static uint32_t ledTimer       = 0;
static bool ledOn              = false;
static uint8_t pulseRemaining  = 0;  // ON phases left in current pulse sequence
static bool    pulseOnPhase    = false;

void setLEDState(ConfigStatus status) {
    switch (status) {
        case CONFIG_OK:
            ledMode = LED_OFF;
            digitalWrite(LED_BUILTIN, LOW);
            ledOn = false;
            break;
        case CONFIG_NO_CARD:
        case CONFIG_FILE_NOT_FOUND:
            ledMode = LED_SLOW_BLINK;
            ledTimer = millis();
            break;
        case CONFIG_PARSE_ERROR:
        case CONFIG_VALIDATION_ERROR:
            ledMode = LED_FAST_BLINK;
            ledTimer = millis();
            break;
        default:
            break;
    }
}

void pulseTable(uint8_t tableIndex) {
    pulseRemaining = tableIndex + 1;  // table_0 → 1 blink, table_1 → 2, …
    pulseOnPhase   = true;
    ledMode        = LED_PULSE;
    ledTimer       = millis();
    ledOn          = true;
    digitalWrite(LED_BUILTIN, HIGH);
}

void updateLED() {
    if (ledMode == LED_OFF) return;

    if (ledMode == LED_PULSE) {
        uint32_t interval = pulseOnPhase ? PULSE_ON_MS : PULSE_OFF_MS;
        if (millis() - ledTimer >= interval) {
            ledTimer = millis();
            if (pulseOnPhase) {
                // End of ON phase: turn off, consume one blink
                pulseRemaining--;
                digitalWrite(LED_BUILTIN, LOW);
                ledOn = false;
                if (pulseRemaining == 0) {
                    ledMode = LED_OFF;  // sequence complete
                } else {
                    pulseOnPhase = false;  // enter inter-blink gap
                }
            } else {
                // End of gap: start next ON phase
                pulseOnPhase = true;
                ledOn = true;
                digitalWrite(LED_BUILTIN, HIGH);
            }
        }
        return;
    }

    // LED_SLOW_BLINK / LED_FAST_BLINK
    uint32_t interval = (ledMode == LED_FAST_BLINK) ? 100 : 500;
    if (millis() - ledTimer >= interval) {
        ledTimer = millis();
        ledOn = !ledOn;
        digitalWrite(LED_BUILTIN, ledOn ? HIGH : LOW);
    }
}
