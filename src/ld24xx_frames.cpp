#include "ld24xx_frames.h"

#include <stdio.h>
#include <string.h>

static const uint8_t HEADER[4] = {0xF4, 0xF3, 0xF2, 0xF1};
static const uint8_t FOOTER[4] = {0xF8, 0xF7, 0xF6, 0xF5};

static uint16_t le16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }

bool Ld24xxParser::feed(uint8_t byte, Ld24xxReading* out) {
    if (_n < 4) {                                   // hunting for the header
        if (byte != HEADER[_n]) _n = 0;
        if (byte == HEADER[_n]) _buf[_n++] = byte;
        return false;
    }
    _buf[_n++] = byte;
    if (_n < 6) return false;
    const size_t len = le16(_buf + 4);
    if (len < (_hasDistance ? 13u : 11u) || len > MAX_DATA) {               // not a report (a command ACK is shorter) or line noise
        _n = 0;
        return false;
    }
    if (_n < 6 + len + 4) return false;
    _n = 0;

    const uint8_t* d = _buf + 6;
    if (memcmp(d + len, FOOTER, 4) != 0) return false;
    if ((d[0] != 0x01 && d[0] != 0x02) || d[1] != 0xAA || d[len - 2] != 0x55) return false;
    // The last byte is 0 on the LD2410. The LD2412 puts other values there (seen: 01, 02, 03, F2) while something moves.
    if (_hasDistance && d[len - 1] != 0x00) return false;
    out->state = d[2];
    out->movingCm = le16(d + 3);
    out->movingEnergy = d[5];
    out->stillCm = le16(d + 6);
    out->stillEnergy = d[8];
    if (_hasDistance) out->distanceCm = le16(d + 9);
    else out->distanceCm = (out->state & 1) ? out->movingCm : (out->state & 2) ? out->stillCm : 0;
    return out->state <= 3;
}

size_t formatLd24xxReading(char* out, size_t size, const Ld24xxReading& r) {
    const int len = snprintf(out, size,
        "{\"state\":%u,\"moving_cm\":%u,\"moving_energy\":%u,\"still_cm\":%u,\"still_energy\":%u,\"distance_cm\":%u}",
        r.state, r.movingCm, r.movingEnergy, r.stillCm, r.stillEnergy, r.distanceCm);
    return (len > 0 && (size_t)len < size) ? (size_t)len : 0;
}
