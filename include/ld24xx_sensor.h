#ifndef LD24XX_SENSOR_H
#define LD24XX_SENSOR_H

#include <Arduino.h>
#include "constants.h"
#include "ld2412_config.h"
#include "ld24xx_frames.h"
#include "pins.h"
#include "radar_model.h"
#include "task_registry.h"


#ifdef PRESENCE_RADAR_LD2412
enum Ld2412Request : uint8_t { LD2412_REQ_NONE, LD2412_REQ_READ, LD2412_REQ_MAX_GATE, LD2412_REQ_CALIBRATE };
enum Ld2412Result : uint8_t { LD2412_NOT_READ, LD2412_OK, LD2412_NO_ANSWER, LD2412_REFUSED };
static const uint8_t LD2412_LAST_GATE = 13;

struct Ld2412Settings {     // as last read from the radar; valid unless result is NOT_READ or NO_ANSWER
    Ld2412Result result;
    Ld2412Basic basic;
    uint8_t gateCm;
    bool calibrating;
};
#endif

class Ld24xxSensor {
public:
    void begin();
    void update();

    bool isPresent() const { return _presence; }    // from the UART reports
    // The last UART report; false while the radar has sent none for LD24XX_DATA_TIMEOUT_MS. Any task.
    bool reading(Ld24xxReading* out);

#ifdef PRESENCE_RADAR_LD2412
    void controlLoop();                                    // sensor task
    bool request(Ld2412Request r, uint8_t gate = 0);       // any task; false while another one is under way
    Ld2412Settings settings(bool* busy);                   // any task
#endif

private:
    void takeByte(uint8_t c);
#ifdef PRESENCE_RADAR_LD2412
    bool command(uint8_t cmd, const uint8_t* value, size_t len, Ld2412Ack* ack);
    bool configOn();
    void configOff();
    bool readSettings(Ld2412Settings* s);
    Ld2412AckParser _ackParser;
    Ld2412Settings _settings = {};
    Ld2412Request _request = LD2412_REQ_NONE;
    uint8_t _requestGate = 0;
    bool _configOpen = false;
    bool _firstReadDone = false;
    uint32_t _configOffMs = 0;      // when leaving the configuration mode was last asked for
    uint32_t _lastControlMs = 0;
    uint32_t _lastPollMs = 0;
#endif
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
