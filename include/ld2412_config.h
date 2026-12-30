#ifndef LD2412_CONFIG_H
#define LD2412_CONFIG_H

#include <stddef.h>
#include <stdint.h>

// Settings commands of the LD2412, bytes as ESPHome's ld2412 component uses them:
//   command  FD FC FB FA | len (LE) | command (LE) | value       | 04 03 02 01
//   answer   FD FC FB FA | len (LE) | command | 01 | status (LE) | values | 04 03 02 01
// Plain C++ so the host test can run it.
enum Ld2412Command : uint8_t {
    LD2412_SET_BASIC = 0x02,
    LD2412_CALIBRATE = 0x0B,            // dynamic background correction: learns the empty room
    LD2412_READ_RESOLUTION = 0x11,
    LD2412_READ_BASIC = 0x12,
    LD2412_READ_CALIBRATING = 0x1B,
    LD2412_CONFIG_OFF = 0xFE,
    LD2412_CONFIG_ON = 0xFF
};

struct Ld2412Basic {
    uint8_t minGate;
    uint8_t gates;          // the farthest gate + 1
    uint16_t holdS;         // "nobody" comes this long after the last detection
    uint8_t outLevel;
};

struct Ld2412Ack {
    uint8_t command;
    bool ok;
    uint8_t len;            // of the values
    uint8_t values[32];
};

class Ld2412AckParser {
public:
    // Feeds one byte; true when it completes an answer, then *out is filled.
    bool feed(uint8_t byte, Ld2412Ack* out);

private:
    static const size_t MAX_DATA = 4 + 32;
    uint8_t _buf[4 + 2 + MAX_DATA + 4];
    size_t _n = 0;
};

// Returns the frame's length, 0 if it does not fit.
size_t buildLd2412Command(uint8_t* out, size_t size, uint8_t command, const uint8_t* value, size_t valueLen);
bool parseLd2412Basic(const Ld2412Ack& ack, Ld2412Basic* out);
void packLd2412Basic(const Ld2412Basic& b, uint8_t value[5]);
uint8_t ld2412GateCm(uint8_t resolution);   // width of a gate; 0 = unknown value

#endif
