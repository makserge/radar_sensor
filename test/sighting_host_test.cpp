// Host test of the quick "somebody is here" message.   make -C test/host sighting
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "ld2454_sighting.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("  FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

// The radar at 10 frames/s.
struct Radar {
    SightingDetector d;
    uint32_t ms, seq;
    std::vector<Sighting> sent;

    explicit Radar(uint32_t startMs = 5000, uint32_t startSeq = 0) : ms(startMs), seq(startSeq) {}

    void frame(uint8_t mask, int x = 0, int y = 2000, uint8_t slot = 0, uint32_t stepMs = 100) {
        SightingFrame f = {};
        f.seq = seq++;
        f.ms = ms;
        f.mask = mask;
        f.x[slot] = (int16_t)x;
        f.y[slot] = (int16_t)y;
        f.v[slot] = -35;
        Sighting s;
        if (d.add(f, &s)) sent.push_back(s);
        ms += stepMs;
    }
    void empty(int frames) { while (frames-- > 0) frame(0); }
    void person(int frames, int x = 0) { while (frames-- > 0) frame(1, x); }
};

static void arrival() {
    Radar r;
    r.empty(100);
    const uint32_t firstMs = r.ms, firstSeq = r.seq;
    r.person(2);
    CHECK(r.sent.empty());
    r.person(1);
    CHECK(r.sent.size() == 1);                       // the cost: 200 ms after the first detection
    const Sighting s = r.sent[0];
    CHECK(s.n == 1 && s.seq == firstSeq + 2);
    CHECK(s.firstMs == firstMs && s.ms == firstMs + 200);
    CHECK(s.quietMs == firstMs - 5000);
    CHECK(s.slot == 0 && s.x == 0 && s.y == 2000 && s.v == -35);
    r.person(6000);
    CHECK(r.sent.size() == 1);                       // once, however long the person stays
}

static void oneFrameMissed() {
    Radar r;
    r.empty(50);
    const uint32_t firstMs = r.ms;
    r.person(1); r.empty(1); r.person(1);
    CHECK(r.sent.empty());
    r.person(1);
    CHECK(r.sent.size() == 1 && r.sent[0].ms - firstMs == 300);
}

static void noise() {
    Radar r;
    r.empty(50);
    for (int i = 0; i < 200; i++) { r.person(1); r.empty(1 + i % 20 + 2); }     // single detections
    CHECK(r.sent.empty());
    for (int i = 0; i < 100; i++) { r.person(2); r.empty(3); }                  // two in a row
    CHECK(r.sent.empty());
    for (int i = 0; i < 100; i++) r.frame(1, (i % 2) ? 1500 : -1500);           // jumping across the room
    CHECK(r.sent.empty());
    r.empty(5);
    // Noise does not count as presence: the person is reported, and "q" goes back to the start.
    const uint32_t firstMs = r.ms;
    r.person(3);
    CHECK(r.sent.size() == 1 && r.sent[0].quietMs == firstMs - 5000);
}

static void movingPerson() {
    Radar r;
    r.empty(50);
    for (int i = 0; i < 3; i++) r.frame(1, i * 300);                            // 3 m/s
    CHECK(r.sent.size() == 1 && r.sent[0].x == 600);

    Radar slots;                                                               // the radar renumbers its targets
    slots.empty(50);
    slots.frame(1, 100, 2000, 0); slots.frame(4, 150, 2000, 2); slots.frame(2, 200, 2000, 1);
    CHECK(slots.sent.size() == 1 && slots.sent[0].slot == 1 && slots.sent[0].x == 200);
}

static void targetIsTheConfirmedOne() {
    Radar r;
    r.empty(50);
    for (int i = 0; i < 3; i++) {
        SightingFrame f = {};
        f.seq = r.seq++; f.ms = r.ms; r.ms += 100;
        f.mask = 3;
        f.x[0] = (int16_t)(i % 2 ? 3000 : -3000); f.y[0] = 6000;                // slot 0: noise
        f.x[1] = 500; f.y[1] = 1500;                                            // slot 1: a person
        Sighting s;
        if (r.d.add(f, &s)) r.sent.push_back(s);
    }
    CHECK(r.sent.size() == 1 && r.sent[0].slot == 1 && r.sent[0].x == 500);
}

static void lostForSomeSeconds() {
    Radar r;
    r.empty(50); r.person(100);
    CHECK(r.sent.size() == 1);
    r.empty(20); r.person(20);                       // 2 s: not yet
    CHECK(r.sent.size() == 1);
    r.empty(28); r.person(20);                       // back at 2.9 s, confirmed after 3 s: still not
    CHECK(r.sent.size() == 1);
    r.empty(35); r.person(3);
    CHECK(r.sent.size() == 2 && r.sent[1].n == 2 && r.sent[1].quietMs == 3600);
}

static void rateLimit() {
    Radar r;
    r.empty(50); r.person(3);
    CHECK(r.sent.size() == 1);
    r.empty(31); r.person(10);                       // 3.2 s later: too early, still waiting
    CHECK(r.sent.size() == 1);
    r.person(20);                                    // still there when the 5 s are over: reported then
    CHECK(r.sent.size() == 2 && r.sent[1].ms - r.sent[0].ms == SIGHTING_MIN_GAP_MS);

    Radar f;                                         // a worst-case flicker for an hour
    while (f.ms < 3600000) { f.person(3); f.empty(31); }
    CHECK(f.sent.size() > 100);
    for (size_t i = 1; i < f.sent.size(); i++) CHECK(f.sent[i].ms - f.sent[i - 1].ms >= SIGHTING_MIN_GAP_MS);
}

static void quietTimeOfAWaitingSighting() {
    Radar r;
    r.empty(50); r.person(3);
    CHECK(r.sent.size() == 1);
    r.empty(31); r.person(30);                       // held back, then sent when the 5 s are over
    CHECK(r.sent.size() == 2 && r.sent[1].quietMs == 3200);     // the empty time only, not the wait

    Radar v;
    v.empty(50); v.person(3);
    v.empty(35); v.person(8);                        // held back, and gone again before the 5 s are over
    CHECK(v.sent.size() == 1);
    v.empty(452); v.person(3);
    CHECK(v.sent.size() == 2 && v.sent[1].quietMs == 45300);    // counted from the end of the visit not sent

    Radar b;
    b.empty(50); b.person(3);
    b.empty(35); b.person(8);
    b.empty(20); b.person(3);                        // lost for 2.1 s while waiting: still the same visit
    CHECK(b.sent.size() == 2 && b.sent[1].quietMs == 3600);
}

static void startOfWatching() {
    Radar r;
    r.person(100);                                   // already there at boot: not an arrival
    CHECK(r.sent.empty());
    r.empty(40); r.person(3);
    CHECK(r.sent.size() == 1);

    Radar gap;
    gap.empty(100);
    gap.ms += 60000;                                 // the radar was silent for a minute
    gap.person(50);
    CHECK(gap.sent.empty());

    Radar off;
    off.empty(100);
    off.d.reset();                                   // rev2: the radars were off
    off.person(50);
    CHECK(off.sent.empty());
    off.empty(40); off.person(3);
    CHECK(off.sent.size() == 1);

    Radar lateReset;                                 // a reset does not lift the rate limit or restart "n"
    lateReset.empty(50); lateReset.person(3);
    lateReset.d.reset();
    lateReset.empty(32); lateReset.person(3);
    CHECK(lateReset.sent.size() == 1);
    lateReset.person(30);
    CHECK(lateReset.sent.size() == 2 && lateReset.sent[1].n == 2);

    Radar span;                                      // slow frames: 3 detections over 1.2 s confirm nothing
    span.empty(50);
    for (int i = 0; i < 3; i++) span.frame(1, 0, 2000, 0, 600);
    CHECK(span.sent.empty());
}

static void clockWrap() {
    Radar r(0xFFFFFFFFu - 4000, 0xFFFFFFFFu - 41);
    r.empty(41); r.person(3);
    CHECK(r.sent.size() == 1 && r.sent[0].quietMs == 4100 && r.sent[0].ms < 1000);

    Radar longQuiet;                                 // 60 days without anybody
    for (uint32_t i = 0; i < 60u * 86400u * 2u; i++) longQuiet.frame(0, 0, 2000, 0, 500);
    longQuiet.person(3);
    CHECK(longQuiet.sent.size() == 1);
    if (!longQuiet.sent.empty()) CHECK(longQuiet.sent[0].quietMs <= SIGHTING_QUIET_CAP_MS && longQuiet.sent[0].quietMs > SIGHTING_QUIET_CAP_MS - 1000);
}

static void payload() {
    Sighting s = {17, 1234562, 81234337, 81234537, 45200, 0, -120, 1850, -35};
    char out[SIGHTING_JSON_MAX];
    size_t len = formatSighting(out, sizeof(out), s, 81234567, "9f3c21aa");
    CHECK(std::string(out) == "{\"v\":1,\"b\":\"9f3c21aa\",\"n\":17,\"t\":81234567,\"s\":1234562,\"a0\":230,\"a1\":30,"
                              "\"q\":45200,\"p\":[0,-120,1850,-35]}");        // the README example
    CHECK(len == strlen(out));
    CHECK(formatSighting(out, len, s, 81234567, "9f3c21aa") == 0);            // no room for the NUL

    const uint64_t wrapped = 0x100000064ULL;                                  // 49.7 days + 100 ms: ages stay right
    s.ms = 0xFFFFFFF6u; s.firstMs = s.ms - 200;
    formatSighting(out, sizeof(out), s, wrapped, "9f3c21aa");
    CHECK(strstr(out, "\"a0\":310,\"a1\":110,") != nullptr);

    Sighting big = {0xFFFFFFFFu, 0xFFFFFFFFu, 1, 1, 0xFFFFFFFFu, 2, -32767, -32767, -32767};
    len = formatSighting(out, sizeof(out), big, 9223372036854775ULL, "ffffffff");
    CHECK(len > 0 && len < SIGHTING_JSON_MAX);
    printf("  longest payload %u of %u bytes\n", (unsigned)len, (unsigned)SIGHTING_JSON_MAX);
}

int main() {
    arrival();
    oneFrameMissed();
    noise();
    movingPerson();
    targetIsTheConfirmedOne();
    lostForSomeSeconds();
    rateLimit();
    quietTimeOfAWaitingSighting();
    startOfWatching();
    clockWrap();
    payload();
    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("ALL PASSED\n");
    return 0;
}
