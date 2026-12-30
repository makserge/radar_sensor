#ifndef LD24XX_SENSOR_H
#define LD24XX_SENSOR_H

#include <Arduino.h>
#include "constants.h"
#include "ld24xx_frames.h"
#include "pins.h"
#include "radar_model.h"
#include "task_registry.h"


class Ld24xxSensor {
public:
    void begin();
    void update();

    bool isPresent() const { return _presence; }    // from the UART reports
    // The last UART report; false while the radar has sent none for LD24XX_DATA_TIMEOUT_MS. Any task.
    bool reading(Ld24xxReading* out);

private:
    bool _presence = false;
    Ld24xxParser _parser{LD24XX_HAS_DISTANCE};
    Ld24xxReading _reading = {};
    uint32_t _readingMs = 0;
    bool _hasReading = false;
    portMUX_TYPE _lock = portMUX_INITIALIZER_UNLOCKED;
};

extern Ld24xxSensor ld24xxSensor;

void initLd24xxSensorTask();

#endif
