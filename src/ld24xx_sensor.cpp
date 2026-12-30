#include "ld24xx_sensor.h"
#include "node_log.h"

Ld24xxSensor ld24xxSensor;

void Ld24xxSensor::begin() {
    nodeLog.printf("Second radar of this build: %s, %lu baud\n", LD24XX_NAME, (unsigned long)LD24XX_BAUD);
    // UART0 is free: the log goes over USB.
    Serial0.setRxBufferSize(1024);
#ifdef PRESENCE_RADAR_LD2412
    Serial0.begin(LD24XX_BAUD, SERIAL_8N1, LD24XX_RX_PIN, LD2412_TX_PIN);
#else
    Serial0.begin(LD24XX_BAUD, SERIAL_8N1, LD24XX_RX_PIN, -1);   // receive only
#endif
}

void Ld24xxSensor::takeByte(uint8_t c) {
    Ld24xxReading r;
    if (!_parser.feed(c, &r)) return;
    if (!_hasReading) nodeLog.println(LD24XX_NAME " UART data received");
    portENTER_CRITICAL(&_lock);
    _reading = r;
    _readingMs = millis();
    _hasReading = true;
    portEXIT_CRITICAL(&_lock);
}

void Ld24xxSensor::update() {
    while (Serial0.available() > 0) takeByte((uint8_t)Serial0.read());
    // Somebody is there while the radar reports a moving or still target (1, 2, 3). A radar that
    // is unplugged or silent reads as "no one".
    Ld24xxReading last;
    const bool newPresence = reading(&last) && last.state >= 1 && last.state <= 3;
    if (newPresence != _presence) {
        _presence = newPresence;
        nodeLog.printf(LD24XX_NAME " presence: %s\n", _presence ? "DETECTED" : "CLEAR");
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
#ifdef PRESENCE_RADAR_LD2412
        ld24xxSensor.controlLoop();
#endif
        vTaskDelay(pdMS_TO_TICKS(LD24XX_SENSOR_INTERVAL));
    }
}

void initLd24xxSensorTask() {
    xTaskCreatePinnedToCore(
        ld24xxSensorTask, LD24XX_NAME "Task", SENSOR_TASK_STACK_SIZE, NULL,
        SENSOR_TASK_PRIORITY, NULL, 0   // the ESP32-C3 has one core
    );
}
