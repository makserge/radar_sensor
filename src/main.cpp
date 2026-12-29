#include <Arduino.h>
#include "wifi_management.h"
#include "ld2410_sensor.h"
#include "ld2454_sensor.h"
#include "mqtt_manager.h"
#include "ota_trial.h"
#include "web_server_ui.h"

void setup() {
    Serial.begin(115200);
    otaTrialBegin();               // a freshly updated image can still be rolled back from here on
    initWiFiManagement();
    initLd2410SensorTask();
    initLd2454SensorTask();
    initMqttTask();
}

void loop() {
    webUi.loop(); // web UI + OTA; a successful upload reboots from inside this call
    updateWiFiManagement();
    vTaskDelay(pdMS_TO_TICKS(5));
}
