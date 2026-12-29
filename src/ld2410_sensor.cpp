#include "ld2410_sensor.h"

Ld2410Sensor ld2410Sensor;

void Ld2410Sensor::begin() {
    // OUT is high while someone is present. The board has no pull resistor on it, so
    // without the pulldown an unplugged or unpowered radar leaves the pin floating next
    // to the bit-banged panel lines and presence flaps; this way it reads "no one".
    pinMode(RADAR_PRESENCE_PIN, INPUT_PULLDOWN);
}

void Ld2410Sensor::update() {
    bool newPresence = (digitalRead(RADAR_PRESENCE_PIN) == HIGH);
    if (newPresence != _presence) {
        _presence = newPresence;
        Serial.printf("LD2410 presence: %s\n", _presence ? "DETECTED" : "CLEAR");
    }
}


void ld2410SensorTask(void *pvParameters) {
    ld2410Sensor.begin();

    for (;;) {
        waitWhileOtaPaused();
        ld2410Sensor.update();
        vTaskDelay(pdMS_TO_TICKS(LD2410_SENSOR_INTERVAL));
    }
}

void initLd2410SensorTask() {
    xTaskCreatePinnedToCore(
        ld2410SensorTask, "LD2410Task", SENSOR_TASK_STACK_SIZE, NULL,
        SENSOR_TASK_PRIORITY, NULL, 0   // the ESP32-C3 has one core
    );
}
