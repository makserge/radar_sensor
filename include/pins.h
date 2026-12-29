#ifndef PINS_H
#define PINS_H

#include <Arduino.h>

// ESP32-C3 Super Mini. GPIO2, 8 and 9 are strapping pins and stay free.
#define RADAR_RX_PIN        20   // "RX" on the board <- LD2454 TX
#define RADAR_TX_PIN        21   // "TX" on the board -> LD2454 RX
#define RADAR_BAUD          256000
#define RADAR_PRESENCE_PIN  3    // <- LD2410 OUT

#endif
