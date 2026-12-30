#include "mqtt_manager.h"

#include <esp_random.h>
#include <esp_timer.h>
#include "node_log.h"

static MqttManager mqttManager;

// The frames' "pw" (bit0 LD2454 observing, bit1 LD24xx observing) and "sm" (state code). The radars of this node are
// always powered, so both are fixed: both observing, state 'on'.
static const uint8_t FRAMES_PW = 3;
static const char FRAMES_SM = 'A';
static const size_t FRAMES_DRAIN_CHUNK = 16;              // ring entries copied out per spinlock hold
static const uint32_t FRAMES_LOG_INTERVAL_MS = 60000;     // drop counters logged at most this often

static void mqttTask(void *pvParameters) {
    mqttManager.begin();

    for (;;) {
        waitWhileOtaPaused();
        mqttManager.update();
        mqttManager.serviceFrameStream();   // every loop, connected or not: offline it drops, never queues
        if (mqttManager.isConnected()) {
            mqttManager.publishPresence(millis());
            mqttManager.publishDistance(millis());
        }
        vTaskDelay(pdMS_TO_TICKS(40));
    }
}

void initMqttTask() {
    xTaskCreatePinnedToCore(mqttTask, "MqttTask", MQTT_TASK_STACK_SIZE, NULL, MQTT_TASK_PRIORITY, NULL, 0);
}

void MqttManager::begin() {
    _client.setClient(_espClient);
    _client.setServer(MQTT_HOST, MQTT_PORT);
    _client.setBufferSize(4096);
    _client.setSocketTimeout(MQTT_SOCKET_TIMEOUT_S);
    // setup() has started WiFi before this task exists, so esp_random() draws on RF noise here.
    snprintf(_bootId, sizeof(_bootId), "%08lx", (unsigned long)esp_random());
    nodeLog.printf("[MQTT] frames boot id %s\n", _bootId);
}

void MqttManager::update() {
    if (WiFi.status() != WL_CONNECTED) {
        // The dead socket would look connected until lwIP gives up on it (up to minutes; PubSubClient
        // checks the keepalive only in loop()), and every publish into it can block MqttTask for ~10 s.
        // Closed now, the session is re-established after the link returns and publishes "online".
        if (_client.connected()) {
            nodeLog.println("[MQTT] Wi-Fi lost, closing the MQTT connection");
            _espClient.stop();
        }
        return;
    }

    if (!_client.connected()) {
        // Back off between attempts: a refused login or a closed broker port used to be
        // retried every 40 ms, flooding the broker log (and tripping flapping bans).
        uint32_t nowMs = millis();
        if (nowMs - _lastConnectAttemptMs < _reconnectDelayMs) {
            return;
        }
        _lastConnectAttemptMs = nowMs;

        nodeLog.print("Attempting MQTT connection...");
        
        if (_client.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS, 
                            MQTT_STATUS_TOPIC, 1, true, "offline")) {
            nodeLog.println("MQTT connected");
            // Not 0: a broker that drops the session right away (e.g. a duplicate
            // client ID) still gets a gap between reconnects.
            _reconnectDelayMs = MQTT_RECONNECT_MIN_MS;
            _ld24xxPublished = -1;   // resend at once: the retained value may predate the outage
            _client.publish(MQTT_STATUS_TOPIC, "online", true);
            publishDiscovery();
        } else {
            _reconnectDelayMs = constrain(_reconnectDelayMs * 2, MQTT_RECONNECT_MIN_MS, MQTT_RECONNECT_MAX_MS);
            nodeLog.printf("MQTT failed, rc=%d, retrying in %lu s\n",
                          _client.state(), (unsigned long)(_reconnectDelayMs / 1000));
        }
    }
    _client.loop();
}

bool MqttManager::isConnected() {
    return WiFi.status() == WL_CONNECTED && _client.connected();
}

// Second radar: somebody there or not, retained, on change plus a heartbeat.
void MqttManager::publishPresence(uint32_t nowMs) {
    int8_t present = ld24xxSensor.isPresent() ? 1 : 0;
    if (present != _ld24xxPublished || nowMs - _ld24xxPublishedMs >= LD24XX_HEARTBEAT_MS) {
        if (_client.publish(MQTT_LD24XX_TOPIC, present ? "1" : "0", true)) {
            _ld24xxPublished = present;
            _ld24xxPublishedMs = nowMs;
        }
    }
}

void MqttManager::publishDistance(uint32_t nowMs) {
    if (nowMs - _ld24xxDataMs < LD24XX_DATA_INTERVAL_MS) return;
    Ld24xxReading r;
    if (!ld24xxSensor.reading(&r)) return;
    _ld24xxDataMs = nowMs;
    char payload[160];
    const size_t len = formatLd24xxReading(payload, sizeof(payload), r);
    if (len > 0) _client.publish(MQTT_LD24XX_DATA_TOPIC, (const uint8_t*)payload, len, false);
}

// Home Assistant makes the five sensors of the second radar by itself from these retained configs.
void MqttManager::publishDiscovery() {
    static const struct { const char* key; const char* name; const char* unit; const char* extra; } SENSORS[] = {
        {"moving_cm",     "Moving distance",    "cm", ",\"dev_cla\":\"distance\""},
        {"moving_energy", "Moving energy",      "%",  ""},
        {"still_cm",      "Still distance",     "cm", ",\"dev_cla\":\"distance\""},
        {"still_energy",  "Still energy",       "%",  ""},
        {"distance_cm",   "Detection distance", "cm", ",\"dev_cla\":\"distance\""},
    };
    for (const auto& s : SENSORS) {
        char topic[80], payload[420];
        snprintf(topic, sizeof(topic), "homeassistant/sensor/radar_node/%s/config", s.key);
        snprintf(payload, sizeof(payload),
                 "{\"name\":\"%s\",\"uniq_id\":\"radar_node_%s\",\"stat_t\":\"%s\",\"val_tpl\":\"{{value_json.%s}}\","
                 "\"unit_of_meas\":\"%s\",\"stat_cla\":\"measurement\"%s,\"avty_t\":\"%s\",\"exp_aft\":10,"
                 "\"dev\":{\"ids\":[\"radar_node\"],\"name\":\"Radar Node\"}}",
                 s.name, s.key, MQTT_LD24XX_DATA_TOPIC, s.key, s.unit, s.extra, MQTT_STATUS_TOPIC);
        _client.publish(topic, payload, true);
    }
}

// Frames stream (P1 spec section 1). Drains the ring every MqttTask loop, connected or not, so the
// frames never queue up: while Wi-Fi or MQTT is down their batches are dropped and the next published
// batch starts at a later seq. At most one ring's worth per call, so the timer rules always run.
void MqttManager::serviceFrameStream() {
    Ld2454Frame chunk[FRAMES_DRAIN_CHUNK];
    bool publishFailed = false;   // set by the first failed publish: the rest of this call is dropped
    size_t drained = 0;
    while (drained < LD2454_RING_FRAMES) {
        size_t got = ld2454FrameRing.pop(chunk, FRAMES_DRAIN_CHUNK);
        if (got == 0) break;
        drained += got;
        for (size_t i = 0; i < got; i++) {
            checkSighting(chunk[i], publishFailed);   // before the batch: the quick message goes out first
            const Ld2454Batch* closed = _frameBatcher.add(chunk[i], millis());
            if (closed) sendFrameBatch(*closed, publishFailed);
        }
    }
    const Ld2454Batch* closed = _frameBatcher.poll(millis());
    if (closed) sendFrameBatch(*closed, publishFailed);

    uint32_t nowMs = millis();
    uint32_t overflow = ld2454FrameRing.overwritten();
    uint32_t total = overflow + _framesDroppedOffline + _framesDroppedPublish;
    if (total != _framesLoggedTotal && nowMs - _framesLogMs >= FRAMES_LOG_INTERVAL_MS) {
        _framesLoggedTotal = total;
        _framesLogMs = nowMs;
        nodeLog.printf("[FRAMES] dropped since boot: %lu ring overflow, %lu MQTT down, %lu publish failed\n",
                      (unsigned long)overflow, (unsigned long)_framesDroppedOffline,
                      (unsigned long)_framesDroppedPublish);
    }
}

// The quick message for the first confirmed target after a time without any (ld2454_sighting.h). Like the frames it is
// dropped, not queued, while MQTT is down; "n" counts it all the same.
void MqttManager::checkSighting(const Ld2454Frame& frame, bool& publishFailed) {
    static_assert(SIGHTING_SLOTS == LD2454_MAX_TARGETS, "SightingFrame holds every target slot");
    SightingFrame in;
    in.seq = frame.seq;
    in.ms = frame.ms;
    in.mask = frame.mask;
    memcpy(in.x, frame.x, sizeof(in.x));
    memcpy(in.y, frame.y, sizeof(in.y));
    memcpy(in.v, frame.v, sizeof(in.v));

    Sighting sighting;
    if (!_sighting.add(in, &sighting)) return;
    if (publishFailed || !isConnected()) return;
    const uint64_t tMs = (uint64_t)(esp_timer_get_time() / 1000);
    if ((uint32_t)tMs - sighting.ms > SIGHTING_MAX_AGE_MS) return;   // read late (MqttTask was blocked): no longer news
    char payload[SIGHTING_JSON_MAX];
    const size_t len = formatSighting(payload, sizeof(payload), sighting, tMs, _bootId);
    if (len > 0 && !_client.publish(MQTT_LD2454_SIGHTING_TOPIC, (const uint8_t*)payload, len, false)) {
        publishFailed = true;                                        // one write timeout per loop, as for the batches
    }
}

// A publish fails when the socket stays unwritable for ~10 s (a stalled link), so once one has failed
// (publishFailed) the batches after it in the same serviceFrameStream() call are dropped unsent: one
// write timeout per MqttTask loop, as for the other topics, instead of one per batch.
void MqttManager::sendFrameBatch(const Ld2454Batch& batch, bool& publishFailed) {
    static char payload[LD2454_FRAMES_JSON_MAX];   // MqttTask is the only caller
    if (!isConnected()) {
        _framesDroppedOffline += batch.n;   // dropped, not queued: the seq gap shows it downstream
        return;
    }
    if (publishFailed) {
        _framesDroppedPublish += batch.n;
        return;
    }
    uint64_t tMs = (uint64_t)(esp_timer_get_time() / 1000);
    size_t len = formatLd2454Frames(payload, sizeof(payload), batch, tMs, _bootId,
                                    ld2454Sensor.isMultiTargetEnabled(), ld24xxSensor.isPresent(),
                                    FRAMES_PW, FRAMES_SM);
    if (len == 0) {
        _framesDroppedPublish += batch.n;
    } else if (!_client.publish(MQTT_LD2454_FRAMES_TOPIC, (const uint8_t*)payload, len, false)) {
        _framesDroppedPublish += batch.n;
        publishFailed = true;
    }
}
