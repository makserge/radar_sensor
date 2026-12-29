#ifndef LD2410_SENSOR_H
#define LD2410_SENSOR_H

#include <Arduino.h>
#include "constants.h"
#include "pins.h"
#include "task_registry.h"


class Ld2410Sensor {
public:
    void begin();
    void update();

    bool isPresent() const { return _presence; }

private:
    bool _presence = false;
};

extern Ld2410Sensor ld2410Sensor;

void initLd2410SensorTask();

#endif
