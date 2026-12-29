#ifndef LD2454_SIGHTING_H
#define LD2454_SIGHTING_H

#include <stddef.h>
#include <stdint.h>

// The quick "somebody is here" message: the first confirmed LD2454 target after a time without any.
// Pure logic without Arduino headers (tested on the PC: make -C test/host sighting). MqttTask feeds it every frame it
// takes from the frames ring; nothing here changes the frames stream.

static const uint8_t SIGHTING_SLOTS = 3;                 // = LD2454_MAX_TARGETS

// Confirmation: a target of the newest frame, seen near the same place in SIGHTING_HITS of the last SIGHTING_WINDOW
// frames, the newest included. At 10 frames/s that is 200 ms after the first detection (300 ms with one frame missed).
static const uint8_t  SIGHTING_WINDOW = 4;
static const uint8_t  SIGHTING_HITS = 3;
static const uint32_t SIGHTING_SPAN_MS = 600;            // older frames do not count
static const int32_t  SIGHTING_NEAR_MM = 1000;           // a brisk walk (2 m/s) covers 600 mm in 3 frames

static const uint32_t SIGHTING_QUIET_MS = 3000;          // no confirmed target for this long: the next one is reported
static const uint32_t SIGHTING_MIN_GAP_MS = 5000;        // rate limit: an earlier sighting waits, it is not lost
static const uint32_t SIGHTING_FRAME_GAP_MS = 1000;      // no frames for this long: the radar did not watch, start over
static const uint32_t SIGHTING_MAX_AGE_MS = 2000;        // MqttTask was held up longer than this: do not publish
static const uint32_t SIGHTING_QUIET_CAP_MS = 86400000;  // "q" stops growing at 24 h (far from the millis() wrap)

struct SightingFrame {
    uint32_t seq;
    uint32_t ms;                 // millis() when the frame was parsed
    uint8_t mask;                // bit i set = target slot i valid
    int16_t x[SIGHTING_SLOTS];   // mm
    int16_t y[SIGHTING_SLOTS];   // mm
    int16_t v[SIGHTING_SLOTS];   // cm/s
};

struct Sighting {
    uint32_t n;                  // sightings since boot, 1, 2, ...; also counts those that could not be published
    uint32_t seq;                // the confirming frame, numbered as in the frames stream
    uint32_t firstMs;            // parse time of the first frame of the confirmation
    uint32_t ms;                 // parse time of the confirming frame
    uint32_t quietMs;            // watched time without a confirmed target before this visit began
    uint8_t slot;
    int16_t x, y, v;             // the target in the confirming frame
};

class SightingDetector {
public:
    // Frames in ring order. True = report *out now.
    bool add(const SightingFrame& frame, Sighting* out);
    // The radar does not observe (power off, warming up): what comes next is not an arrival until the
    // room has been watched empty for SIGHTING_QUIET_MS again.
    void reset() { _started = false; _count = 0; _absent = false; _waitingQuietMs = 0; }

private:
    bool confirm(uint8_t* slot, uint32_t* firstMs) const;

    SightingFrame _win[SIGHTING_WINDOW] = {};   // _win[0] = newest
    uint8_t _count = 0;
    bool _started = false;
    bool _absent = false;        // watched for SIGHTING_QUIET_MS without a confirmed target
    uint32_t _lastSeenMs = 0;    // the last confirmed target, or the start of watching
    uint32_t _waitingQuietMs = 0;   // quietMs of a sighting not reported yet (rate limit), 0 = none
    bool _limited = false;
    uint32_t _reportedMs = 0;
    uint32_t _n = 0;
};

static const size_t SIGHTING_JSON_MAX = 192;

// Writes the JSON payload and returns its length, 0 if it does not fit. tMs: uptime in ms, its low 32 bits = millis().
size_t formatSighting(char* out, size_t cap, const Sighting& s, uint64_t tMs, const char* bootId);

#endif
