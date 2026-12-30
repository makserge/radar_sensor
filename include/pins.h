#ifndef PINS_H
#define PINS_H

#include <Arduino.h>

// ESP32-C3 Super Mini. GPIO2, 8 and 9 are strapping pins and stay free.
// Chosen for the shortest wires in the 54 x 34 x 16 case. GPIO20/21 stay free:
// those pads are next to the Wi-Fi antenna.
#define RADAR_RX_PIN        3    // "RX" on the board <- LD2454 TX
#define RADAR_TX_PIN        4    // "TX" on the board -> LD2454 RX
#define RADAR_BAUD          256000
#define LD24XX_RX_PIN       5    // <- LD24xx TX (distance and energy)
#define LD2412_TX_PIN       6    // -> LD2412 RX (its settings); not used in the LD2410 build

#endif
