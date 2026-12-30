#include "radar_history.h"
#include "ld2454_sensor.h"
#include "ld24xx_sensor.h"

RadarHistory radarHistory;

void RadarHistory::loop() {
    const uint32_t now = millis();
    if (now - _lastMs < 1000) return;
    _lastMs = now;
    RadarSample r = {};
    r.s = now / 1000;
    for (uint8_t i = 0; i < ld2454Sensor.getTargetCount(); i++) {
        const Ld2454TargetData t = ld2454Sensor.getTarget(i);
        if (!t.valid) continue;
        if (r.targets++ == 0) { r.x = t.x; r.y = t.y; }
    }
    Ld24xxReading second;
    r.state = 255;
    if (ld24xxSensor.reading(&second)) {
        r.state = second.state;
        r.movingCm = second.movingCm; r.movingEnergy = second.movingEnergy;
        r.stillCm = second.stillCm;   r.stillEnergy = second.stillEnergy;
    }
    _ring[_next] = r;
    _next = (_next + 1) % SIZE;
    if (_count < SIZE) _count++;
}
