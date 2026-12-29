#include "ld24xx_sensor.h"

Ld24xxSensor ld24xxSensor;

void Ld24xxSensor::begin() {
    // OUT is high while someone is present. There is no pull resistor on it, so without
    // the pulldown an unplugged or unpowered radar leaves the pin floating; this way it
    // reads "no one".
    pinMode(RADAR_PRESENCE_PIN, INPUT_PULLDOWN);
    Serial.printf("Second radar of this build: %s, %lu baud\n", LD24XX_NAME, (unsigned long)LD24XX_BAUD);
    // UART0 is free: the log goes over USB. Receive only.
    Serial0.setRxBufferSize(1024);
    Serial0.begin(LD24XX_BAUD, SERIAL_8N1, LD24XX_RX_PIN, -1);
}

void Ld24xxSensor::update() {
    bool newPresence = (digitalRead(RADAR_PRESENCE_PIN) == HIGH);
    if (newPresence != _presence) {
        _presence = newPresence;
        Serial.printf(LD24XX_NAME " presence: %s\n", _presence ? "DETECTED" : "CLEAR");
    }
    Ld24xxReading r;
    while (Serial0.available() > 0) {
        if (!_parser.feed((uint8_t)Serial0.read(), &r)) continue;
        if (!_hasReading) Serial.println(LD24XX_NAME " UART data received");
        portENTER_CRITICAL(&_lock);
        _reading = r;
        _readingMs = millis();
        _hasReading = true;
        portEXIT_CRITICAL(&_lock);
    }
}

bool Ld24xxSensor::reading(Ld24xxReading* out) {
    portENTER_CRITICAL(&_lock);
    const bool fresh = _hasReading && millis() - _readingMs < LD24XX_DATA_TIMEOUT_MS;
    if (fresh) *out = _reading;
    portEXIT_CRITICAL(&_lock);
    return fresh;
}


void ld24xxSensorTask(void *pvParameters) {
    ld24xxSensor.begin();

    for (;;) {
        waitWhileOtaPaused();
        ld24xxSensor.update();
        vTaskDelay(pdMS_TO_TICKS(LD24XX_SENSOR_INTERVAL));
    }
}

void initLd24xxSensorTask() {
    xTaskCreatePinnedToCore(
        ld24xxSensorTask, LD24XX_NAME "Task", SENSOR_TASK_STACK_SIZE, NULL,
        SENSOR_TASK_PRIORITY, NULL, 0   // the ESP32-C3 has one core
    );
}
