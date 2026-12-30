# Radar Node

An ESP32-C3 Super Mini with two mmWave radars, an HLK-LD2454 (where the people are: up to 3 targets with coordinates and speed) and a presence radar, an HLK-LD2410B or an HLK-LD2412 (is somebody there, how far away, and how strong the reflection is). It publishes what they see over MQTT for the Home Assistant app **Presence Map**, which turns it into zones such as a desk or a bed.

The radars used to sit on the [LED Matrix Node](https://github.com/makserge/LedMatrixSensorNode). The frames stream is the same, under its own topic prefix.

## Wiring

Schematic: [`schematics/radar_sensor.kicad_sch`](schematics/radar_sensor.kicad_sch) (KiCad 10), as [PDF](schematics/radar_sensor.pdf).

| Super Mini | Goes to | Note |
|---|---|---|
| `5V` | LD2454 `5V`, LD2410B `VCC`, C1 `+` | Also the point where the supply comes in (see below) |
| `G` | LD2454 `G`, LD2410B `GND`, C1 `-` | |
| `3` | LD2454 `T` | 256000 baud |
| `4` | LD2454 `R` | |
| `5` | LD2410B `TX` | Presence, distance and energy, 256000 baud |
| `6` | LD2412 `RX` | LD2412 build only: its settings from the web page |

C1 is 1000 µF / 10 V (13 x 8 mm) next to the radars. The LD2454 connector J1 has the order of the radar's own connector (`5V`, `G`, `T`, `R`), so a 1:1 cable fits. J2 is the LD2410B header as printed on the board (`OUT`, `TX`, `RX`, `GND`, `VCC`, 1.27 mm pitch); `OUT` and `RX` stay open: the node takes presence from the reports on `TX` and only listens to the LD2410. GPIO2, 8 and 9 are strapping pins of the ESP32-C3 and stay free.

**Power:** there is no power connector, to save space. Solder a 5 V cable (at least 1 A) straight to the `5V` and `G` pads of the Super Mini; `TP1` and `TP2` in the schematic are these two solder points. USB is for flashing only: do not plug it in while the external 5 V is on, on many of these boards `5V` is wired directly to the USB supply.

The radars are powered all the time: the power switch and night schedule of the matrix board revision 2 were not taken over.

The LD2410B has Bluetooth on by default, with the factory password `HiLink`: anyone within a few metres can change its settings with the HLKRadarTools app. Change the password in that app, or switch Bluetooth off there.

## Two builds: LD2410 or LD2412

The second radar is chosen at build time. Flash the build that matches the module:

| | `ld2410` | `ld2412` |
|---|---|---|
| Module | HLK-LD2410B (or C), 35 x 7 mm | HLK-LD2412, 28 x 12 mm |
| UART | 256000 baud | 115200 baud |
| Header | 5 pins, 1.27 mm: `OUT TX RX GND VCC` | two short ends, 2.54 mm: `OUT GND 5V` and `TX RX GND 3V3` |
| MQTT topics | `radar_node/radar/ld2410`, `.../data` | `radar_node/radar/ld2412`, `.../data` |

The GPIOs are the same for both. An LD2412 takes `5V`, `GND`, `TX` to `5` and `RX` to `6`; its `OUT` stays open; leave its `3V3` pin open (it is powered by 5 V **or** 3.3 V, not both). The KiCad schematic shows the LD2410B; the wiring with an LD2412 is drawn in [`schematics/wiring_ld2412.svg`](schematics/wiring_ld2412.svg). An LD2412 does not fit a 50 x 25 mm case when both radars look straight ahead; see the tilted layout below.

The web update does not tell the two builds apart: take care to upload the right one. The serial log names the radar at start.

## Enclosure

Layouts to scale with the wiring, for a case of 60 x 35 mm and one of 50 x 25 mm (**both drawn with the earlier pins** `T`->6, `R`->7, `OUT`->3 (no longer used), `TX`->4: use the table above when soldering). Both hold both radars, the LD2454 (35 x 17 mm, drawn as 35 x 16) above the narrow LD2410B (35 x 7 mm):

- [`enclosure/case_60x35.svg`](enclosure/case_60x35.svg): the Super Mini beside the radars, the two radars 9 mm apart. About 16 mm deep. USB stays reachable for flashing.
- [`enclosure/case_50x25.svg`](enclosure/case_50x25.svg): the Super Mini behind the radars, lying sideways so its antenna end is clear of them. About 18 mm deep, walls 1 mm, **no play in height**. USB is shut inside: flash before closing the case, then over Wi-Fi.

The Super Mini's Wi-Fi antenna is weak: keep radar boards, wires and metal away from that end. No radar is wired to the pads next to the antenna for this reason. None of this is measured yet: before printing a case, compare the Wi-Fi signal (RSSI) of the bare board and of the assembled stack in the place of installation, and check that the radars do not disturb each other.

A third case is for the LD2412:

- [`enclosure/case_54x34x16.svg`](enclosure/case_54x34x16.svg): assembly drawing with wire lengths, 54 x 34 x 16 mm outside, 50 x 29 x 14 mm inside (width x height x depth). The Super Mini lies flat at the back, top left, antenna to the left; C1 and the LD2454 (45 degrees down, pads on the right) are in front of it, the LD2412 stands upright on the right, turned 45 degrees to the right. Cover and back wall 1 mm, not thicker: the LD2454 (35 x 17 mm) at 45 degrees takes up all 14 mm of depth by estimated part heights, without a connector; about 42 degrees leaves 0.5 mm of play. Both radars are used without connectors or pin headers, the wires go straight to the pads. Measure your module first. With its pads on the right the LD2454 swaps left and right: set *Left and right* of the sensor to *Mirrored* in Presence Map. The fit and the view of the radars through the cover are not tested.

The 60 x 35 and 50 x 25 drawings still show the earlier, smaller 100 µF capacitor.

In the other two cases both radars look straight ahead through a plastic cover about 1 mm thick, with about 6 mm of air behind it. Check the board sizes and the position of the connectors on your own modules.

## Build and flash

Needs [PlatformIO](https://platformio.org/).

```bash
cp include/secrets.example.h include/secrets.h   # then fill in the MQTT broker, user and password
pio run -e ld2410 -t upload                      # or -e ld2412; first time over USB
pio device monitor
```

If the Super Mini does not show up as a serial port, hold `BOOT`, press `RESET`, release `BOOT` and upload again.

On the first start the node opens the Wi-Fi network **Radar Node**: connect to it and choose your network (the portal stays open for 3 minutes, then the backup network from `secrets.h` is tried, if set). The serial log shows the IP address.

Later updates go over Wi-Fi: open `http://<node-ip>/`, choose `.pio/build/ld2410/firmware.bin` (or `.pio/build/ld2412/firmware.bin`) and press **Flash**. A file that is not a radar node image is refused, and an update that does not come up is rolled back.

## Web page

`http://<node-ip>/` shows what both radars report now, the log, the firmware update and the Wi-Fi reset. No login: anybody in your network can open it.

| Address | Content |
|---|---|
| `/api/radar` | JSON, both radars now |
| `/api/history` | CSV, once a second for the last 10 minutes |
| `/api/log` | the last 4 KB of the log, each line with the uptime in seconds |

With an LD2412 the page also shows its settings and can change two things, stored in the radar itself:

- **Farthest distance.** The radar also sees through walls: set it to the size of the room if it reports somebody in an empty one.
- **Calibrate empty room.** The radar learns the background. Nobody may be in the room; until it is done the page shows that the radar sends nothing and presence is 0.

Nothing is changed without a press of a button. Without the `RX` wire everything else works and the page says that the radar does not answer.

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
| `radar_node/radar/ld2410/data` | JSON, below | every second; not retained |

`radar_node/radar/ld2410/data` (`ld2412` in that build) comes once a second while the radar is sending:

```json
{"state":3,"moving_cm":120,"moving_energy":64,"still_cm":150,"still_energy":80,"distance_cm":150}
```

`state` is 0 nobody, 1 moving, 2 still, 3 both; distances are in cm, energies 0 to 100. Home Assistant creates the five sensors of the device **Radar Node** by itself (MQTT discovery). Presence Map does not use these values. The node takes no commands over MQTT.

Check that it works:

```bash
mosquitto_sub -h <broker> -u <user> -P <password> -v -t 'radar_node/#'
```

### Frames

```json
{"v":1,"b":"9f3c21aa","t":81234567,"s":1234560,"n":5,"a0":480,"a1":40,"mt":1,"p2":1,"pw":3,"sm":"A","f":[[0,480,0,-15,1193,55]]}
```

Every parsed LD2454 frame, in batches; not retained, dropped (not queued) while MQTT is down. The batch holds the frames `s` … `s+n-1` of boot `b` (random per boot), so a gap in the numbers means lost frames. `t` is the uptime in ms; `a0` / `a1` the age in ms of the first / last frame; `f` lists the frames with targets as `[k, age, slot, x, y, speed, …]` (k = number − `s`; mm, cm/s); `mt` is multi-target mode, `p2` the second radar. `pw` is always 3 and `sm` always `A` (both radars powered and watching).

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
