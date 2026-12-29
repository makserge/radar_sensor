#include "ld2454_sighting.h"

#include <stdio.h>

static bool nearby(const SightingFrame& a, uint8_t i, const SightingFrame& b, uint8_t j) {
    const int64_t dx = (int32_t)a.x[i] - b.x[j];
    const int64_t dy = (int32_t)a.y[i] - b.y[j];
    return dx * dx + dy * dy <= (int64_t)SIGHTING_NEAR_MM * SIGHTING_NEAR_MM;
}

// The radar may move a target to another slot, so the place is compared, not the slot number.
bool SightingDetector::confirm(uint8_t* slot, uint32_t* firstMs) const {
    const SightingFrame& now = _win[0];
    for (uint8_t i = 0; i < SIGHTING_SLOTS; i++) {
        if (!(now.mask & (1u << i))) continue;
        uint8_t hits = 1;
        uint32_t first = now.ms;
        for (uint8_t k = 1; k < _count && hits < SIGHTING_HITS; k++) {
            const SightingFrame& old = _win[k];
            if (now.ms - old.ms > SIGHTING_SPAN_MS) break;
            for (uint8_t j = 0; j < SIGHTING_SLOTS; j++) {
                if ((old.mask & (1u << j)) && nearby(now, i, old, j)) {
                    hits++;
                    first = old.ms;
                    break;
                }
            }
        }
        if (hits >= SIGHTING_HITS) {
            *slot = i;
            *firstMs = first;
            return true;
        }
    }
    return false;
}

bool SightingDetector::add(const SightingFrame& frame, Sighting* out) {
    if (_started && frame.ms - _win[0].ms >= SIGHTING_FRAME_GAP_MS) reset();
    if (!_started) {
        _started = true;
        _lastSeenMs = frame.ms;
    }
    for (uint8_t k = SIGHTING_WINDOW - 1; k > 0; k--) _win[k] = _win[k - 1];
    _win[0] = frame;
    if (_count < SIGHTING_WINDOW) _count++;

    if (_limited && frame.ms - _reportedMs >= SIGHTING_MIN_GAP_MS) _limited = false;

    uint8_t slot = 0;
    uint32_t firstMs = 0;
    if (!confirm(&slot, &firstMs)) {
        const uint32_t quiet = frame.ms - _lastSeenMs;
        if (quiet >= SIGHTING_QUIET_MS) _absent = true;
        if (quiet > SIGHTING_QUIET_CAP_MS) _lastSeenMs = frame.ms - SIGHTING_QUIET_CAP_MS;
        return false;
    }
    if (_absent) {
        const uint32_t quiet = firstMs - _lastSeenMs;
        if (quiet >= SIGHTING_QUIET_MS) _waitingQuietMs = quiet;   // else: back just before the time was up
        _absent = false;
    }
    _lastSeenMs = frame.ms;
    if (_waitingQuietMs == 0 || _limited) return false;   // a waiting sighting goes out when the limit is over, if still there

    out->n = ++_n;
    out->seq = frame.seq;
    out->firstMs = firstMs;
    out->ms = frame.ms;
    out->quietMs = _waitingQuietMs;
    out->slot = slot;
    out->x = frame.x[slot];
    out->y = frame.y[slot];
    out->v = frame.v[slot];
    _waitingQuietMs = 0;
    _limited = true;
    _reportedMs = frame.ms;
    return true;
}

size_t formatSighting(char* out, size_t cap, const Sighting& s, uint64_t tMs, const char* bootId) {
    const uint32_t t32 = (uint32_t)tMs;
    const int len = snprintf(out, cap,
        "{\"v\":1,\"b\":\"%s\",\"n\":%lu,\"t\":%llu,\"s\":%lu,\"a0\":%lu,\"a1\":%lu,\"q\":%lu,\"p\":[%u,%d,%d,%d]}",
        bootId, (unsigned long)s.n, (unsigned long long)tMs, (unsigned long)s.seq,
        (unsigned long)(t32 - s.firstMs), (unsigned long)(t32 - s.ms), (unsigned long)s.quietMs,
        (unsigned)s.slot, s.x, s.y, s.v);
    return len > 0 && (size_t)len < cap ? (size_t)len : 0;
}
