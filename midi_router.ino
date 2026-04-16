// Teensy 4.1 USB MIDI CC Router
//
// Routes USB MIDI Control Change messages between 4 virtual cables
// based on a JSON config file on the SD card.
//
// Arduino IDE settings:
//   Board:    Teensy 4.1
//   USB Type: MIDI x4
//   CPU:      600 MHz (default)
//
// Requires: ArduinoJson v7 (install via Library Manager)

#include <SD.h>
#include "config.h"
#include "router.h"
#include "led.h"

static const uint32_t SD_CHECK_INTERVAL_MS = 1000;
static const uint8_t  MAX_MIDI_PER_LOOP    = 64;

static RouterConfig routerConfig;
static uint32_t sdCheckTimer = 0;
static bool sdWasPresent = false;

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);

    ConfigStatus status = loadConfig(routerConfig);
    setLEDState(status);

    sdWasPresent = (status != CONFIG_NO_CARD);
    sdCheckTimer = millis();
}

void loop() {
    // --- MIDI Processing: drain pending messages (capped to keep SD/LED responsive) ---
    uint8_t drained = 0;
    while (drained < MAX_MIDI_PER_LOOP && usbMIDI.read()) {
        drained++;
        if (!routerConfig.valid) continue;

        uint8_t type    = usbMIDI.getType();
        uint8_t channel = usbMIDI.getChannel();  // 1-16
        uint8_t data1   = usbMIDI.getData1();
        uint8_t data2   = usbMIDI.getData2();
        uint8_t cable   = usbMIDI.getCable();    // 0-3

        if (cable >= NUM_CABLES) continue;

        if (type == usbMIDI.ControlChange) {
            handleCC(routerConfig.cables[cable], channel, data1, data2, cable);
        } else {
            if (routerConfig.cables[cable].pass_unmatched) {
                passthrough(type, data1, data2, channel, cable);
            }
        }
    }

    // --- SD Card Hot-Reload Check (throttled to 1 Hz) ---
    if (millis() - sdCheckTimer >= SD_CHECK_INTERVAL_MS) {
        sdCheckTimer = millis();
        checkSDCardReload();
    }

    // --- LED Update (non-blocking) ---
    updateLED();
}

void checkSDCardReload() {
    bool present = SD.mediaPresent();

    if (!sdWasPresent && present) {
        // Card just inserted — reload config (loadConfig calls SD.begin internally)
        ConfigStatus status = loadConfig(routerConfig);
        setLEDState(status);
    } else if (sdWasPresent && !present) {
        // Card just removed — stop routing and signal the error state
        routerConfig.valid = false;
        setLEDState(CONFIG_NO_CARD);
    }

    sdWasPresent = present;
}
