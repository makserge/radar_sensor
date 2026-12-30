#include "node_log.h"

NodeLog nodeLog;

void NodeLog::put(char c) {
    _buf[_total % SIZE] = c;
    _total++;
}

size_t NodeLog::write(const uint8_t* data, size_t len) {
    char stamp[16];
    snprintf(stamp, sizeof(stamp), "%lu ", (unsigned long)(millis() / 1000));
    portENTER_CRITICAL(&_mux);
    for (size_t i = 0; i < len; i++) {
        if (data[i] == '\r') continue;
        if (_lineStart) for (const char* p = stamp; *p; p++) put(*p);
        _lineStart = data[i] == '\n';
        put((char)data[i]);
    }
    portEXIT_CRITICAL(&_mux);
    Serial.write(data, len);
    return len;
}

String NodeLog::recent() {
    String out;
    char* copy = (char*)malloc(SIZE + 1);
    if (!copy) return out;
    portENTER_CRITICAL(&_mux);
    const size_t n = _total < SIZE ? _total : SIZE;
    for (size_t i = 0; i < n; i++) copy[i] = _buf[(_total - n + i) % SIZE];
    const bool cut = _total > SIZE;
    portEXIT_CRITICAL(&_mux);
    copy[n] = 0;
    const char* start = copy;
    if (cut) {                          // the oldest line has lost its beginning
        const char* nl = strchr(copy, '\n');
        if (nl) start = nl + 1;
    }
    out = start;
    free(copy);
    return out;
}
