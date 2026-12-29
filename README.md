# Radar Node

An ESP32-C3 Super Mini with two mmWave radars, an HLK-LD2454 (where the people are: up to 3 targets with coordinates and speed) and an HLK-LD2410C (is somebody there). It publishes what they see over MQTT for the Home Assistant app **Presence Map**, which turns it into zones such as a desk or a bed.

The radars used to sit on the [LED Matrix Node](https://github.com/makserge/LedMatrixSensorNode). The frames stream is the same, under its own topic prefix.

## Wiring

Schematic: [`schematics/radar_sensor.kicad_sch`](schematics/radar_sensor.kicad_sch) (KiCad 10), as [PDF](schematics/radar_sensor.pdf).

| Super Mini | Goes to | Note |
|---|---|---|
| `5V` | LD2454 `5V`, LD2410C `VCC`, C1 `+` | From USB. The LD2454 needs more than 200 mA |
| `G` | LD2454 `G`, LD2410C `GND`, C1 `-` | |
| `20` (`RX`) | LD2454 `T` | 256000 baud |
| `21` (`TX`) | LD2454 `R` | |
| `3` | LD2410C `OUT` | High while somebody is there |

C1 is 100 µF / 10 V next to the radars. The LD2454 connector J1 has the order of the radar's own connector (`5V`, `G`, `T`, `R`), so a 1:1 cable fits. J2 is the LD2410C header as printed on the board (`TX`, `RX`, `OUT`, `GND`, `VCC`); only `OUT`, `GND` and `VCC` are connected. GPIO2, 8 and 9 are strapping pins of the ESP32-C3 and stay free.

The radars are powered all the time: the power switch and night schedule of the matrix board revision 2 were not taken over.

The LD2410C has Bluetooth on by default, with the factory password `HiLink`: anyone within a few metres can change its settings with the HLKRadarTools app. Change the password in that app, or switch Bluetooth off there.

## Enclosure

Layouts to scale with the wiring, for a case of 60 x 35 mm and one of 50 x 25 mm:

- [`enclosure/case_60x35.svg`](enclosure/case_60x35.svg): LD2454 above the LD2410C, the Super Mini beside them. About 16 mm deep.
- [`enclosure/case_50x25.svg`](enclosure/case_50x25.svg): **LD2454 only**, the Super Mini behind it. About 19 mm deep. The two radars do not fit side by side or one above the other in this size.

Both radars look straight ahead through a plastic cover about 1 mm thick, with about 6 mm of air behind it. Check the board sizes and the position of the LD2454 connector on your own modules before printing a case.

## Build and flash

Needs [PlatformIO](https://platformio.org/).

```bash
cp include/secrets.example.h include/secrets.h   # then fill in the MQTT broker, user and password
pio run -t upload                                # first time over USB
pio device monitor
```

If the Super Mini does not show up as a serial port, hold `BOOT`, press `RESET`, release `BOOT` and upload again.

On the first start the node opens the Wi-Fi network **Radar Node**: connect to it and choose your network (the portal stays open for 3 minutes, then the backup network from `secrets.h` is tried, if set). The serial log shows the IP address.

Later updates go over Wi-Fi: open `http://<node-ip>/`, choose `.pio/build/esp32c3_supermini/firmware.bin` and press **Flash**. A file that is not a radar node image is refused, and an update that does not come up is rolled back.

## Set up Presence Map

1. In Home Assistant open the Presence Map app, **Configuration**.
2. Change **node_prefix** from `led_matrix_node` to `radar_node`.
3. Save and restart the app. The sensor keeps its place on the map and the zones stay.

## MQTT topics

| Topic | Payload | When |
|---|---|---|
| `radar_node/sensors/status` | `online` / `offline` | Retained; `offline` is the last will |
| `radar_node/radar/ld2454/frames` | JSON, below | every 500 ms with targets, else every 5 s |
| `radar_node/radar/ld2454/sighting` | JSON, below | the first sighting after an empty room, at least 5 s apart |
| `radar_node/radar/ld2410` | `1` / `0` | Retained; on change, else every 60 s |

The node sends no Home Assistant discovery configs and takes no commands.

Check that it works:

```bash
mosquitto_sub -h <broker> -u <user> -P <password> -v -t 'radar_node/#'
```

### Frames

```json
{"v":1,"b":"9f3c21aa","t":81234567,"s":1234560,"n":5,"a0":480,"a1":40,"mt":1,"p2":1,"pw":3,"sm":"A","f":[[0,480,0,-15,1193,55]]}
```

Every parsed LD2454 frame, in batches; not retained, dropped (not queued) while MQTT is down. The batch holds the frames `s` … `s+n-1` of boot `b` (random per boot), so a gap in the numbers means lost frames. `t` is the uptime in ms; `a0` / `a1` the age in ms of the first / last frame; `f` lists the frames with targets as `[k, age, slot, x, y, speed, …]` (k = number − `s`; mm, cm/s); `mt` is multi-target mode, `p2` the LD2410. `pw` is always 3 and `sm` always `A` (both radars powered and watching).

### Quick message for the first sighting

```json
{"v":1,"b":"9f3c21aa","n":17,"t":81234567,"s":1234562,"a0":230,"a1":30,"q":45200,"p":[0,-120,1850,-35]}
```

Sent at once when the LD2454 sees somebody after watching at least 3 s without a target, so a light can react faster than with the batches. A target must appear within 1 m of the same place in 3 of the last 4 frames. `n` counts the sightings since boot, `a0` / `a1` are the age of the first / last frame of the confirmation, `q` how long the room was watched empty, `p` is `[slot, x, y, speed]`. Details are in [`include/ld2454_sighting.h`](include/ld2454_sighting.h).

## Test on the PC

```bash
make -C test
```

## Notes

- The web page has no login: anyone on the local network can update the firmware or reset the Wi-Fi settings. Requests from other websites are refused.
- `lib/PubSubClient` is PubSubClient 2.8.0 with two fixes (a read that times out inside a packet closes the connection; a topic length past the received bytes is not parsed).
