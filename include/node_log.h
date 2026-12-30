#ifndef NODE_LOG_H
#define NODE_LOG_H

#include <Arduino.h>

// The log: USB as before, and the last 4 KB are kept for the web page (GET /api/log). Any task.
class NodeLog : public Print {
public:
    size_t write(uint8_t c) override { return write(&c, 1); }
    size_t write(const uint8_t* data, size_t len) override;
    using Print::write;
    String recent();                    // whole lines, oldest first, each with the uptime in seconds

private:
    void put(char c);                   // _mux held
    static const size_t SIZE = 4096;
    char _buf[SIZE];
    uint32_t _total = 0;                // characters ever written; the next one goes to _total % SIZE
    bool _lineStart = true;
    portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
};

extern NodeLog nodeLog;

#endif
