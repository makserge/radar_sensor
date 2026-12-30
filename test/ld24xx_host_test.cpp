#include <stdio.h>
#include <string.h>

#include "ld2412_config.h"
#include "ld24xx_frames.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static int feedAll(Ld24xxParser& p, const uint8_t* data, size_t n, Ld24xxReading* out) {
    int got = 0;
    for (size_t i = 0; i < n; i++) got += p.feed(data[i], out) ? 1 : 0;
    return got;
}

int main() {
    // basic mode: both, moving 120 cm / 64, still 150 cm / 80, distance 300 cm
    const uint8_t basic[] = {0xF4,0xF3,0xF2,0xF1, 0x0D,0x00, 0x02,0xAA,0x03, 0x78,0x00,0x40, 0x96,0x00,0x50, 0x2C,0x01,
                             0x55,0x00, 0xF8,0xF7,0xF6,0xF5};
    Ld24xxParser p(true);
    Ld24xxReading r = {};
    CHECK(feedAll(p, basic, sizeof(basic), &r) == 1);
    CHECK(r.state == 3 && r.movingCm == 120 && r.movingEnergy == 64);
    CHECK(r.stillCm == 150 && r.stillEnergy == 80 && r.distanceCm == 300);

    // engineering mode: the same target data, 22 extra bytes before 55 00
    uint8_t eng[45] = {0xF4,0xF3,0xF2,0xF1, 0x23,0x00};
    memcpy(eng + 6, basic + 6, 11);
    eng[6] = 0x01;
    eng[39] = 0x55; eng[40] = 0x00;
    memcpy(eng + 41, basic + 19, 4);
    Ld24xxReading e = {};
    CHECK(feedAll(p, eng, sizeof(eng), &e) == 1);
    CHECK(e.movingCm == 120 && e.distanceCm == 300);

    // noise, a doubled F4, a cut frame and a command ACK do not stop the next frame
    const uint8_t noise[] = {0x00, 0xF4, 0xF4, 0x13, 0xF4};
    CHECK(feedAll(p, noise, sizeof(noise), &r) == 0);
    CHECK(feedAll(p, basic, sizeof(basic), &r) == 1);
    CHECK(feedAll(p, basic, 10, &r) == 0);
    CHECK(feedAll(p, basic, sizeof(basic), &r) + feedAll(p, basic, sizeof(basic), &r) >= 1);
    const uint8_t ack[] = {0xFD,0xFC,0xFB,0xFA, 0x04,0x00, 0xFF,0x01,0x00,0x00, 0x04,0x03,0x02,0x01};
    CHECK(feedAll(p, ack, sizeof(ack), &r) == 0);
    CHECK(feedAll(p, basic, sizeof(basic), &r) == 1);

    // a broken footer, check byte or state is refused
    const size_t broken[] = {22, 18, 8};
    for (size_t i : broken) {
        uint8_t bad[sizeof(basic)];
        memcpy(bad, basic, sizeof(basic));
        bad[i] = 0x7F;
        CHECK(feedAll(p, bad, sizeof(bad), &r) == 0);
    }

    // the two example frames of Hi-Link's "LD2410B serial communication protocol"
    const uint8_t docBasic[] = {0xF4,0xF3,0xF2,0xF1, 0x0D,0x00, 0x02,0xAA,0x02,0x51,0x00,0x00,0x00,0x00,0x3B,0x00,0x00,0x55,0x00,
                                0xF8,0xF7,0xF6,0xF5};
    CHECK(feedAll(p, docBasic, sizeof(docBasic), &r) == 1);
    CHECK(r.state == 2 && r.movingCm == 81 && r.movingEnergy == 0 && r.stillCm == 0 && r.stillEnergy == 59 && r.distanceCm == 0);
    const uint8_t docEng[] = {0xF4,0xF3,0xF2,0xF1, 0x23,0x00,
        0x01,0xAA,0x03,0x1E,0x00,0x3C,0x00,0x00,0x39,0x00,0x00,0x08,0x08,0x3C,0x22,0x05,0x03,0x03,0x04,0x03,0x06,0x05,0x00,0x00,
        0x39,0x10,0x13,0x06,0x06,0x08,0x04,0x60,0x01,0x55,0x00, 0xF8,0xF7,0xF6,0xF5};
    CHECK(feedAll(p, docEng, sizeof(docEng), &r) == 1);
    CHECK(r.state == 3 && r.movingCm == 30 && r.movingEnergy == 60 && r.stillCm == 0 && r.stillEnergy == 57);

    // LD2412: 11 data bytes, no detection distance. Built from the layout ESPHome reads, not a captured frame.
    const uint8_t l12[] = {0xF4,0xF3,0xF2,0xF1, 0x0B,0x00, 0x02,0xAA,0x03, 0x78,0x00,0x40, 0x96,0x00,0x50,
                           0x55,0x00, 0xF8,0xF7,0xF6,0xF5};
    Ld24xxParser q(false);
    CHECK(feedAll(q, l12, sizeof(l12), &r) == 1);
    CHECK(r.state == 3 && r.movingCm == 120 && r.movingEnergy == 64 && r.stillCm == 150 && r.stillEnergy == 80);
    CHECK(r.distanceCm == 120);                    // the moving target
    CHECK(feedAll(p, l12, sizeof(l12), &r) == 0);  // too short for an LD2410
    // captured from a module: the last data byte is not 0 while something moves
    const uint8_t l12moving[] = {0xF4,0xF3,0xF2,0xF1, 0x0B,0x00, 0x02,0xAA,0x03, 0x96,0x00,0x64, 0xE2,0x00,0x11,
                                 0x55,0xF2, 0xF8,0xF7,0xF6,0xF5};
    CHECK(feedAll(q, l12moving, sizeof(l12moving), &r) == 1);
    CHECK(r.state == 3 && r.movingCm == 150 && r.movingEnergy == 100 && r.stillCm == 226 && r.distanceCm == 150);
    uint8_t still[sizeof(l12)];
    memcpy(still, l12, sizeof(l12));
    still[8] = 2;
    CHECK(feedAll(q, still, sizeof(still), &r) == 1 && r.distanceCm == 150);
    still[8] = 0;
    CHECK(feedAll(q, still, sizeof(still), &r) == 1 && r.distanceCm == 0);

    char json[160];
    const Ld24xxReading max = {3, 65535, 255, 65535, 255, 65535};
    CHECK(formatLd24xxReading(json, sizeof(json), max) > 0);
    CHECK(formatLd24xxReading(json, 20, max) == 0);
    formatLd24xxReading(json, sizeof(json), {1, 90, 55, 0, 0, 90});
    CHECK(strcmp(json, "{\"state\":1,\"moving_cm\":90,\"moving_energy\":55,\"still_cm\":0,\"still_energy\":0,\"distance_cm\":90}") == 0);

    // LD2412 settings
    uint8_t cmd[32];
    const uint8_t on[] = {0x01, 0x00};
    const uint8_t onFrame[] = {0xFD,0xFC,0xFB,0xFA, 0x04,0x00, 0xFF,0x00, 0x01,0x00, 0x04,0x03,0x02,0x01};
    CHECK(buildLd2412Command(cmd, sizeof(cmd), LD2412_CONFIG_ON, on, 2) == sizeof(onFrame) && memcmp(cmd, onFrame, sizeof(onFrame)) == 0);
    CHECK(buildLd2412Command(cmd, 11, LD2412_CONFIG_OFF, nullptr, 0) == 0);
    CHECK(buildLd2412Command(cmd, 12, LD2412_CONFIG_OFF, nullptr, 0) == 12);
    const uint8_t basicAck[] = {0xFD, 0xFD,0xFC,0xFB,0xFA, 0x09,0x00, 0x12,0x01,0x00,0x00, 0x01,0x0E,0x2C,0x01,0x00, 0x04,0x03,0x02,0x01};
    Ld2412AckParser ap;
    Ld2412Ack ak = {};
    int acks = 0;
    for (uint8_t b : l12moving) acks += ap.feed(b, &ak);      // reports are not answers
    CHECK(acks == 0);
    for (uint8_t b : basicAck) acks += ap.feed(b, &ak);
    Ld2412Basic bs = {};
    CHECK(acks == 1 && parseLd2412Basic(ak, &bs));
    CHECK(bs.minGate == 1 && bs.gates == 14 && bs.holdS == 300 && bs.outLevel == 0);
    uint8_t v5[5];
    packLd2412Basic(bs, v5);
    CHECK(memcmp(v5, basicAck + 11, 5) == 0);
    ak.ok = false;
    CHECK(!parseLd2412Basic(ak, &bs));
    const uint8_t tooLong[] = {0xFD,0xFC,0xFB,0xFA, 0xFF,0x00, 0x12};
    for (uint8_t b : tooLong) CHECK(!ap.feed(b, &ak));
    acks = 0;
    for (uint8_t b : basicAck) acks += ap.feed(b, &ak);
    CHECK(acks == 1);
    CHECK(ld2412GateCm(0) == 75 && ld2412GateCm(1) == 50 && ld2412GateCm(3) == 20 && ld2412GateCm(9) == 0);

    if (failures == 0) printf("LD24xx ALL PASSED\n");
    return failures ? 1 : 0;
}
