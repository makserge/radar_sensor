// Settings of the LD2412 over its RX wire. Everything here runs in the sensor task, which owns the UART;
// the web page only leaves a request.
#include "ld24xx_sensor.h"
#include "node_log.h"

#ifdef PRESENCE_RADAR_LD2412

static const uint32_t ACK_TIMEOUT_MS = 300;
static const uint32_t FIRST_READ_MS = 5000;          // after the start: the radar has booted by then
static const uint32_t CALIBRATION_POLL_MS = 5000;

bool Ld24xxSensor::command(uint8_t cmd, const uint8_t* value, size_t len, Ld2412Ack* ack) {
    uint8_t frame[32];
    const size_t n = buildLd2412Command(frame, sizeof(frame), cmd, value, len);
    if (n == 0) return false;
    Serial0.write(frame, n);
    const uint32_t start = millis();
    while (millis() - start < ACK_TIMEOUT_MS) {
        while (Serial0.available() > 0) {
            const uint8_t c = (uint8_t)Serial0.read();
            takeByte(c);                              // reports still under way are not lost
            if (_ackParser.feed(c, ack) && ack->command == cmd) return ack->ok;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    return false;
}

bool Ld24xxSensor::configOn() {
    const uint8_t v[2] = {0x01, 0x00};
    Ld2412Ack ack;
    _configOpen = true;                               // even without an answer: it may have got the command
    return command(LD2412_CONFIG_ON, v, sizeof(v), &ack) || command(LD2412_CONFIG_ON, v, sizeof(v), &ack);
}

// In configuration mode the radar sends no reports, so leaving it is repeated until the radar confirms or reports again.
void Ld24xxSensor::configOff() {
    Ld2412Ack ack;
    _configOffMs = millis();
    if (command(LD2412_CONFIG_OFF, nullptr, 0, &ack)) _configOpen = false;
}

bool Ld24xxSensor::readSettings(Ld2412Settings* s) {
    Ld2412Ack ack;
    if (!command(LD2412_READ_BASIC, nullptr, 0, &ack) || !parseLd2412Basic(ack, &s->basic)) return false;
    if (!command(LD2412_READ_RESOLUTION, nullptr, 0, &ack) || ack.len < 1) return false;
    s->gateCm = ld2412GateCm(ack.values[0]);
    if (!command(LD2412_READ_CALIBRATING, nullptr, 0, &ack) || ack.len < 1) return false;
    s->calibrating = ack.values[0] != 0;
    return true;
}

void Ld24xxSensor::controlLoop() {
    const uint32_t now = millis();
    Ld2412Request req = LD2412_REQ_NONE;
    uint8_t gate = 0;
    portENTER_CRITICAL(&_lock);
    if (_request != LD2412_REQ_NONE) { req = _request; gate = _requestGate; }
    const bool calibrating = _settings.calibrating;
    portEXIT_CRITICAL(&_lock);

    if (_configOpen && now - _lastControlMs >= 1000) {
        _lastControlMs = now;
        if ((int32_t)(_readingMs - _configOffMs) > 0) _configOpen = false;   // a report since then: it has left the mode
        else configOff();
    }
    if (req == LD2412_REQ_NONE) {
        const bool first = !_firstReadDone && now >= FIRST_READ_MS;
        const bool poll = calibrating && now - _lastPollMs >= CALIBRATION_POLL_MS;
        if (!first && !poll) return;
        req = LD2412_REQ_READ;
    }
    _firstReadDone = true;
    _lastPollMs = now;

    Ld2412Settings s = {};
    Ld2412Ack ack;
    Ld2412Result result = LD2412_NO_ANSWER;
    if (configOn() && readSettings(&s)) {
        result = LD2412_OK;
        if (req == LD2412_REQ_MAX_GATE) {
            Ld2412Basic wanted = s.basic;             // the other settings stay as the radar has them
            wanted.gates = gate + 1;
            uint8_t v[5];
            packLd2412Basic(wanted, v);
            const bool sent = wanted.minGate <= gate && command(LD2412_SET_BASIC, v, sizeof(v), &ack);
            if (!readSettings(&s)) result = LD2412_NO_ANSWER;
            else if (!sent || s.basic.gates != wanted.gates) result = LD2412_REFUSED;
            nodeLog.printf("LD2412 farthest gate %u: %s\n", gate, result == LD2412_OK ? "set" : "NOT set");
        } else if (req == LD2412_REQ_CALIBRATE) {
            if (command(LD2412_CALIBRATE, nullptr, 0, &ack)) s.calibrating = true; else result = LD2412_REFUSED;
            nodeLog.printf("LD2412 calibration: %s\n", result == LD2412_OK ? "started" : "NOT started");
        }
    }
    configOff();
    if (calibrating && result == LD2412_OK && !s.calibrating) nodeLog.println("LD2412 calibration: finished");
    if (result == LD2412_NO_ANSWER) {
        if (_settings.result != LD2412_NO_ANSWER) nodeLog.println("LD2412 does not answer commands: is its RX on GPIO6?");
    } else if (_settings.result == LD2412_NOT_READ || _settings.result == LD2412_NO_ANSWER) {
        nodeLog.printf("LD2412 settings: gates %u to %u of %u cm, hold %u s\n", s.basic.minGate, s.basic.gates - 1, s.gateCm, s.basic.holdS);
    }
    s.result = result;
    portENTER_CRITICAL(&_lock);
    if (result == LD2412_NO_ANSWER) { _settings.result = result; _settings.calibrating = false; }
    else _settings = s;
    if (_request == req) _request = LD2412_REQ_NONE;
    portEXIT_CRITICAL(&_lock);
}

bool Ld24xxSensor::request(Ld2412Request r, uint8_t gate) {
    portENTER_CRITICAL(&_lock);
    const bool free = _request == LD2412_REQ_NONE;
    if (free) { _request = r; _requestGate = gate; }
    portEXIT_CRITICAL(&_lock);
    return free;
}

Ld2412Settings Ld24xxSensor::settings(bool* busy) {
    portENTER_CRITICAL(&_lock);
    const Ld2412Settings s = _settings;
    *busy = _request != LD2412_REQ_NONE;
    portEXIT_CRITICAL(&_lock);
    return s;
}

#endif
