#ifndef RADAR_HISTORY_H
#define RADAR_HISTORY_H

#include <Arduino.h>

// What both radars reported, once a second for the last 10 minutes, for the web page (GET /api/history).
// Only the loop task uses it (the web server runs there too).
struct RadarSample {
    uint32_t s;             // uptime
    int16_t x, y;           // first LD2454 target, mm; valid if targets > 0
    uint16_t movingCm, stillCm;
    uint8_t targets;
    uint8_t state;          // of the second radar, 255 = it sends nothing
    uint8_t movingEnergy, stillEnergy;
};

class RadarHistory {
public:
    void loop();
    size_t count() const { return _count; }
    const RadarSample& at(size_t i) const { return _ring[(_next + SIZE - _count + i) % SIZE]; }   // 0 = oldest

private:
    static const size_t SIZE = 600;
    RadarSample _ring[SIZE];
    size_t _next = 0, _count = 0;
    uint32_t _lastMs = 0;
};

extern RadarHistory radarHistory;

#endif
