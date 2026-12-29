#ifndef PINS_H
#define PINS_H

#include <Arduino.h>

// ESP32-C3 Super Mini. GPIO2, 8 and 9 are strapping pins and stay free.
// The LD2454 stays off GPIO20/21: those pads are next to the Wi-Fi antenna.
#define RADAR_RX_PIN        6    // "RX" on the board <- LD2454 TX
#define RADAR_TX_PIN        7    // "TX" on the board -> LD2454 RX
#define RADAR_BAUD          256000
#define RADAR_PRESENCE_PIN  3    // <- LD24xx OUT
#define LD24XX_RX_PIN       4    // <- LD24xx TX (distance and energy; nothing is sent to the radar)

#endif
