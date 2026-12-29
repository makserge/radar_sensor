#ifndef CONSTANTS_H
#define CONSTANTS_H

#include <Arduino.h>
#include "pins.h"
#include "radar_model.h"
#include "secrets.h"

static const uint16_t MQTT_PORT = 1883;
static const char* const MQTT_CLIENT_ID = "Radar_Node";
static const unsigned long MQTT_RECONNECT_MIN_MS = 2000;   // gap between connect attempts, doubled after each failure ...
static const unsigned long MQTT_RECONNECT_MAX_MS = 60000;  // ... up to this
static const uint16_t MQTT_SOCKET_TIMEOUT_S = 5;           // CONNACK / packet read timeout (PubSubClient default: 15 s)

// The node has its own prefix: Presence Map takes it in its option node_prefix.
static const char* const MQTT_STATUS_TOPIC         = "radar_node/sensors/status";
static const char* const MQTT_LD24XX_TOPIC         = "radar_node/radar/" LD24XX_SLUG;
static const char* const MQTT_LD24XX_DATA_TOPIC    = "radar_node/radar/" LD24XX_SLUG "/data";
static const char* const MQTT_LD2454_FRAMES_TOPIC  = "radar_node/radar/ld2454/frames";
static const char* const MQTT_LD2454_SIGHTING_TOPIC = "radar_node/radar/ld2454/sighting";   // rules: ld2454_sighting.h

static const unsigned long LD24XX_SENSOR_INTERVAL = 50;
static const unsigned long LD24XX_DATA_TIMEOUT_MS = 2000;  // no valid UART frame for this long: nothing is published
static const unsigned long LD24XX_DATA_INTERVAL_MS = 1000; // distance and energy go out this often
static const unsigned long LD2454_SENSOR_INTERVAL = 50;
static const unsigned long LD2454_DATA_TIMEOUT_MS = 10000;
static const unsigned long LD2454_CONFIG_RETRY_MIN_MS = 2000; // first retry after a failed attempt, doubles each time
static const unsigned long LD2454_CONFIG_RETRY_MS = 60000;    // backoff ceiling
static const unsigned long LD2454_ACK_TIMEOUT_MS = 1500;
static const unsigned long LD2454_COMMAND_GAP_MS = 25;
static const unsigned long LD2454_RESTART_GAP_MS = 1000;

// LD2454 frames stream (MQTT_LD2454_FRAMES_TOPIC): every parsed frame goes through a ring from
// LD2454Task to MqttTask, which publishes the frames in batches. A batch never spans a pause of
// LD2454_RESTART_GAP_MS between two frames.
static const uint16_t LD2454_RING_FRAMES = 64;            // 6.4 s at 10 frames/s; a power of two
static const uint32_t LD2454_STREAM_BATCH_MS = 500;       // while targets exist: one batch per 500 ms
static const uint32_t LD2454_STREAM_IDLE_MS = 5000;       // no targets: a heartbeat batch this often
static const uint8_t LD2454_STREAM_MAX_FRAMES = 20;       // frames with targets listed in one batch, at most
static const uint32_t LD24XX_HEARTBEAT_MS = 60000;        // presence topic: on change, else this often

static const char* const WIFI_PORTAL_NAME = "Radar Node";
static const uint16_t WIFI_CONFIG_TIMEOUT = 180;
static const unsigned long WIFI_BACKUP_TIMEOUT_MS = 15000;
static const unsigned long WIFI_RECONNECT_INTERVAL_MS = 30000;      // offline this long -> new connect attempt, repeated
static const unsigned long WIFI_SWITCH_NETWORK_AFTER_MS = 600000;   // offline this long -> other network (primary <-> backup), if a backup is set
static const unsigned long WIFI_PRIMARY_RETRY_MIN_MS = 300000;
static const unsigned long WIFI_PRIMARY_RETRY_MAX_MS = 3600000;
static const unsigned long WIFI_PRIMARY_CONNECT_TIMEOUT_MS = 20000; // switch not connected by then -> back to the backup

static const uint32_t LD2454_STARTUP_DELAY_MS = 5000;
static const uint32_t SENSOR_TASK_STACK_SIZE = 4096;
static const uint8_t SENSOR_TASK_PRIORITY = 1;
static const uint32_t MQTT_TASK_STACK_SIZE = 8192;
static const uint8_t MQTT_TASK_PRIORITY = 1;

// Extra DNS suffix the web UI accepts in the Host header (e.g. an office zone),
// on top of IP literals, single-label names and local-only suffixes.
// Override with -D WEB_EXTRA_HOST_SUFFIX=\".corp.example.com\".
#ifndef WEB_EXTRA_HOST_SUFFIX
#define WEB_EXTRA_HOST_SUFFIX ""
#endif

#endif
