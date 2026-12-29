#ifndef LD24XX_FRAMES_H
#define LD24XX_FRAMES_H

#include <stddef.h>
#include <stdint.h>

// The report frames of the LD2410 (B, C) and the LD2412, basic or engineering mode:
//   F4 F3 F2 F1 | len (LE) | type 01/02 | AA | state | moving cm (LE) | moving energy | still cm (LE) | still energy |
//   [LD2410: distance cm (LE)] | [engineering extras] | 55 00 | F8 F7 F6 F5
// LD2410: 256000 baud, from Hi-Link's protocol document. LD2412: 115200 baud, layout as ESPHome's ld2412 reads it.
// Plain C++ so the host test can run it.
struct Ld24xxReading {
    uint8_t state;          // 0 nobody, 1 moving, 2 still, 3 both
    uint16_t movingCm;
    uint8_t movingEnergy;   // 0..100
    uint16_t stillCm;
    uint8_t stillEnergy;    // 0..100
    uint16_t distanceCm;    // detection distance
};

class Ld24xxParser {
public:
    // hasDistance: the report carries a detection distance (LD2410). Without it (LD2412) distanceCm is the
    // moving target's distance, or the still one's when nothing moves.
    explicit Ld24xxParser(bool hasDistance) : _hasDistance(hasDistance) {}
    // Feeds one byte; true when it completes a valid report frame, then *out is filled.
    bool feed(uint8_t byte, Ld24xxReading* out);

private:
    static const size_t MAX_DATA = 64;    // a basic frame has 13 data bytes, an engineering one 35
    uint8_t _buf[4 + 2 + MAX_DATA + 4];
    size_t _n = 0;
    const bool _hasDistance;
};

// The MQTT payload; returns its length, 0 if it does not fit.
size_t formatLd24xxReading(char* out, size_t size, const Ld24xxReading& r);

#endif
