#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>

#include "constants.h"
#include "ld24xx_sensor.h"
#include "ld2454_sensor.h"
#include "ld2454_frames.h"
#include "ld2454_sighting.h"

// PubSubClient waits for CONNACK, and for the rest of a packet, in a tight
// `while (!available())` loop. Sleeping a tick whenever nothing has arrived turns that spin into a real wait.
class MqttSocket : public WiFiClient {
public:
    int available() override {
        int n = WiFiClient::available();
        if (n == 0) vTaskDelay(1);
        return n;
    }
};

class MqttManager {
public:
    void begin();
    void update();
    void publishPresence(uint32_t nowMs);   // the second radar's topic
    void publishDistance(uint32_t nowMs);   // its distance and energy
    void serviceFrameStream();
    bool isConnected();

private:
    void publishDiscovery();
    void sendFrameBatch(const Ld2454Batch& batch, bool& publishFailed);
    void checkSighting(const Ld2454Frame& frame, bool& publishFailed);

    MqttSocket _espClient;
    PubSubClient _client;
    uint32_t _lastConnectAttemptMs = 0;
    uint32_t _reconnectDelayMs = 0;   // minimum gap from the last connect attempt to the next one

    char _bootId[9] = "";             // 8 hex digits, random per boot (frames "b")
    Ld2454FrameBatcher _frameBatcher;
    SightingDetector _sighting;
    uint32_t _framesDroppedOffline = 0;   // frames in batches closed while MQTT was down
    uint32_t _framesDroppedPublish = 0;   // frames in batches whose publish failed
    uint32_t _framesLogMs = 0;
    uint32_t _framesLoggedTotal = 0;

    int8_t _ld24xxPublished = -1;     // last presence value sent since the connect; -1 = none yet
    uint32_t _ld24xxPublishedMs = 0;
    uint32_t _ld24xxDataMs = 0;
};

void initMqttTask();

#endif
