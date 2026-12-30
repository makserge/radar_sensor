#include "ld2412_config.h"

#include <string.h>

static const uint8_t HEADER[4] = {0xFD, 0xFC, 0xFB, 0xFA};
static const uint8_t FOOTER[4] = {0x04, 0x03, 0x02, 0x01};

size_t buildLd2412Command(uint8_t* out, size_t size, uint8_t command, const uint8_t* value, size_t valueLen) {
    const size_t total = 4 + 2 + 2 + valueLen + 4;
    if (total > size || valueLen > 253) return 0;
    memcpy(out, HEADER, 4);
    out[4] = (uint8_t)(2 + valueLen);
    out[5] = 0;
    out[6] = command;
    out[7] = 0;
    if (valueLen) memcpy(out + 8, value, valueLen);
    memcpy(out + 8 + valueLen, FOOTER, 4);
    return total;
}

bool Ld2412AckParser::feed(uint8_t byte, Ld2412Ack* out) {
    if (_n < 4) {
        if (byte != HEADER[_n]) _n = 0;
        if (byte == HEADER[_n]) _buf[_n++] = byte;
        return false;
    }
    _buf[_n++] = byte;
    if (_n < 6) return false;
    const size_t len = _buf[4] | (_buf[5] << 8);
    if (len < 4 || len > MAX_DATA) {
        _n = 0;
        return false;
    }
    if (_n < 6 + len + 4) return false;
    _n = 0;
    const uint8_t* d = _buf + 6;
    if (memcmp(d + len, FOOTER, 4) != 0 || d[1] != 0x01) return false;
    out->command = d[0];
    out->ok = d[2] == 0 && d[3] == 0;
    out->len = (uint8_t)(len - 4);
    memcpy(out->values, d + 4, out->len);
    return true;
}

bool parseLd2412Basic(const Ld2412Ack& ack, Ld2412Basic* out) {
    if (ack.command != LD2412_READ_BASIC || !ack.ok || ack.len < 5) return false;
    out->minGate = ack.values[0];
    out->gates = ack.values[1];
    out->holdS = (uint16_t)(ack.values[2] | (ack.values[3] << 8));
    out->outLevel = ack.values[4];
    return true;
}

void packLd2412Basic(const Ld2412Basic& b, uint8_t value[5]) {
    value[0] = b.minGate;
    value[1] = b.gates;
    value[2] = (uint8_t)(b.holdS & 0xFF);
    value[3] = (uint8_t)(b.holdS >> 8);
    value[4] = b.outLevel;
}

uint8_t ld2412GateCm(uint8_t resolution) {
    switch (resolution) {
        case 0: return 75;
        case 1: return 50;
        case 3: return 20;
        default: return 0;
    }
}
