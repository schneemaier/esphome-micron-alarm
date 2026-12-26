# ESPHome Micron Alarm

ESPHome custom component for interfacing **Micron** alarm panels (**SCORPION / Lynx** series) with Home Assistant using a standard 80 MHz **ESP8266 (Wemos D1 Mini)**.

## Current Status & Supported Panels

| Panel Family | Frame Format | Status |
|---|---|---|
| **8-Zone** (`Micron SCORPION Z8020C` / Z4120C / Z6020C) | 24-bit (1 cmd + 2 status bytes, ~32 ms/frame) | **Verified working** — auto-detection, Zones 1–8, partitions A/B, 3-state (`OFF` / `ON` / `BLINKING` @ 2 Hz) indicators, `alarm` & `fault` detection, bidirectional keypad reading & command sending |
| **16-Zone** (`Micron SCORPION Z16040C`) | 40-bit (1 cmd + 4 status bytes, ~25 ms/frame, 4 partition subframes) | **Verified & implemented** — 40-bit auto-detection, 4-partition subframe aggregation (`00`=A, `10`=B, `01`=C, `11`=D), Zones 1–16, per-partition Armed (`zoneA`–`zoneD` + lock), Alarm Bell (`alarm`), System Fault (`fault`), Night Armed (`night`), AC/Power (`m`) & On-Battery (`battery`), Keypad Beeps (`beepA`–`beepD`), 10-cycle blink detection, and 4-subframe `Status` display |

- Tested with **ESPHome 2026.12+** (Arduino framework on ESP8266).
- Uses a **single interrupt pin (`clock_pin` with `INTERRUPT_ANY_EDGE`)** — no second clock pin is required.
- Includes a standalone ESP8266 **MX-900 Panel Emulator & Protocol Tester** in [`mx900-tester/`](mx900-tester/) for bench testing a disconnected MX-900 keypad in both 24-bit and 40-bit modes.
- Includes a standalone ESP8266 **8-Zone (Z8020C) Settings Programmer** in [`micron-8z-programmer/`](micron-8z-programmer/) to read/export all 178 panel settings to CSV, write factory defaults, program from CSV, and run non-programming utilities (event history `80#`, faults `89#`, clock, auto-arm, quick controls).

---

## Hardware Schematic

![Schematic](Schematic.png)

PDF version: [Schematic.pdf](Schematic.pdf)

| Wemos D1 Mini Pin | Config Key | Notes |
|---|---|---|
| `D1` (`GPIO5`) | `clock_pin` (`inverted: true`) | Single `ANY_EDGE` interrupt pin |
| `D2` (`GPIO4`) | `data_in_pin` (`inverted: true`) | Bus data input via voltage divider |
| `D5` (`GPIO14`) | `data_out_pin` | Open-collector NPN driver to pull `DATA` low |
| `D6` (`GPIO12`) | `siren_in_pin` *(optional, `inverted: true`)* | Siren status input |
| `D8` (`GPIO15`) | `siren_out_pin` *(optional)* | Siren output control |

---

## Bus Protocol Notes

Physical `CLOCK` idles **HIGH (~12–13.8 V)** and `DATA` is open-collector **active-LOW** (hence `inverted: true` on `clock_pin` and `data_in_pin`). The two directions use opposite clock phases:

1. **Keypad → Panel (cycles 0–7, 7-bit keypad scan code `0x40..0x01`):**
   - Cycle 0 falling edge is the start pulse (`bit 7 = 0`).
   - Keypad (or ESPHome) drives bits `6..0` (`0x40` down to `0x01`) on **physical rising edges 0–6** and releases `DATA` on **rising edge 7**.
   - Panel (and ESPHome) samples keypad bits on **physical falling edges 1–7**.
   - Each keypress is transmitted in **2 consecutive frames**.
2. **Panel → Keypad (cycles 8–23 for 8-zone, 8–39 for 16-zone):**
   - Panel updates status bits on **physical falling edges**; keypad and ESPHome sample them on **physical rising edges**.
   - **8-Zone (`Z8020C`) 3-state decoding:** Every state repeats twice consecutively; blinking indicators toggle 2 frames ON / 2 frames OFF. The component applies a 3-frame majority noise filter and drives blinking `binary_sensor` entities synchronously at **2 Hz** (`250 ms` ON / `250 ms` OFF). An active alarm (`alarm`) is detected when Zone A or Zone B is blinking along with an alarming zone (distinguishing alarm from Programming Data Mode); a blinking Mains LED (`M`) sets `fault`. `b7` (`0x0080`, `beepA` / legacy `beep3`) is Partition A's beeper and `b15` (`0x8000`, `beepB` / legacy `beep1`) is Partition B's beeper — each produces a constant tone while ON (the panel pulses the bit to create short, double, long, and delay beep patterns).
   - **16-Zone (`Z16040C`) 4-partition subframes (bench-verified on MX-900):** 40-bit frames with ~4.46 ms inter-frame gap; `byte[2] & 0xC0` (`b23`–`b22`) selects the partition subframe (`00` = Partition A, `10` = Partition B, `01` = Partition C, `11` = Partition D), cycling `B → C → D → A` every ~100 ms:
     - `b27`–`b24` (`0x0F000000`): Per-partition keypad beepers (`b24`=Beep A, `b25`=Beep B, `b26`=Beep C, `b27`=Beep D — constant tone while ON; panel pulses patterns); `b31`–`b28` unused on MX-900.
     - `b21` (`0x00200000`): AC / Power plug (`m`; blinking = on battery / AC fail → `battery`).
     - `b20` (`0x00100000`): Bell / Alarm active (`alarm`, animates bell & lock icon on MX-900).
     - `b19` (`0x00080000`): System Fault `!` (`fault`).
     - `b18` (`0x00040000`): Per-partition Armed / Lock (`zoneA`–`zoneD`, paired with `b23`–`b22`).
     - `b16` (`0x00010000`): Night Armed / Moon icon (`night`).
     - `b15`–`b0` (`0x0000FFFF`): Zones 1–16 MSB-first per partition, aggregated across all 4 subframes.
     - Blinking uses a 10-cycle (~1 s) window to track normal 16-zone ~400 ms half-period blinks cleanly. The `Status` text sensor reports all 4 subframes as `A:XXXXXXXX B:XXXXXXXX C:XXXXXXXX D:XXXXXXXX`.

---

## Installation & Configuration

### External Component

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/schneemaier/esphome-micron-alarm
      ref: master
    refresh: 10s
```

### Component Usage

```yaml
micron:
  id: alarm1
  clock_pin:
    number: D1
    inverted: true
  data_in_pin:
    number: D2
    inverted: true
  data_out_pin: D5
  siren_in_pin:       # optional
    number: D6
    inverted: true
  siren_out_pin: D8   # optional
  update_interval: 60s
  connected:
    name: "Alarm Connected"
  zoneA:
    name: "Alarm Zone A Indicator"
  zoneB:
    name: "Alarm Zone B Indicator"
  # zoneC / zoneD available for 16-zone panels
  m:
    name: "Alarm M Indicator"
  battery:
    name: "Alarm On Battery"
  alarm:
    name: "Alarm Triggered"
  fault:
    name: "Alarm System Fault"
  night:
    name: "Alarm Night Armed"
  beepA:
    name: "Alarm Beep A"
  beepB:
    name: "Alarm Beep B"
  # beepC / beepD available for 16-zone panels (legacy beep1 / beep3 also supported)
  zone1:
    name: "Alarm Presence Zone 1"
  zone2:
    name: "Alarm Presence Zone 2"
  zone3:
    name: "Alarm Presence Zone 3"
  zone4:
    name: "Alarm Presence Zone 4"
  zone5:
    name: "Alarm Presence Zone 5"
  zone6:
    name: "Alarm Presence Zone 6"
  zone7:
    name: "Alarm Presence Zone 7"
  zone8:
    name: "Alarm Presence Zone 8"
  # zone9..zone16 available for 16-zone panels
  test2:
    name: "Alarm Test 2"
  siren:
    name: "Siren Status"
  keypad:
    name: "Keypad"
  keypadhex:
    name: "Keypad Hex"
  status:
    name: "Status"
```

### Sending Keypad Commands

- **Key sequences (`0–9`, `*`, `#`) via ESPHome action:**
  ```yaml
  - micron.press:
      id: alarm1
      keys: "1234#"
  ```
- **Function keys (`F1`, `F2`, `F3`) or raw 7-bit keypad codes via lambda:**
  ```yaml
  - lambda: |-
      id(alarm1).write(micron::MICRON_KEYPAD_F1);
  ```

See [example-config.yaml](example-config.yaml) for a complete ready-to-flash configuration including **ESPHome Web Server v3**, a **Keypad Command** text input box, and all **15 individual keypad buttons** (`1–9`, `*`, `0`, `#`, `F1`, `F2`, `F3`).

---

## Standalone MX-900 Bench Emulator (`mx900-tester/`)

To verify 8-zone (24-bit) and reverse-engineer 16-zone (40-bit) icons, subframes, and buzzer tones directly on a disconnected **MX-900** keypad without needing a 16-zone alarm panel or ESPHome, see [`mx900-tester/README.md`](mx900-tester/README.md).

It provides:
- A standalone Arduino-ESP8266 sketch (`mx900-tester/mx900-tester.ino`) that fits in **1 MB flash** (`~27%` flash, zero third-party libraries) with an offline Web UI (`http://192.168.4.1`) for 24-bit / 40-bit mode switching, 16/32-bit `OFF/ON/BLINK` toggling, 4-subframe editing, a 1-bit Auto-Walker, and live keypad RX decoding.
- Electrical schematic ([`mx900-tester/schematic.svg`](mx900-tester/schematic.svg) / [`mx900-tester/schematic.png`](mx900-tester/schematic.png)) using **BC182** NPN transistors (with both active `Q3` and passive resistor-divider RX options).
- Step-by-step **Debian / Ubuntu Linux** compile and upload instructions via `arduino-cli`.

---

## Home Assistant Integration & MX-900 Lovelace Card

This repository includes a **HACS-compatible Home Assistant custom integration** in [`custom_components/micron_alarm/`](custom_components/micron_alarm/) that wraps your ESPHome Micron device into:

1. A native **`alarm_control_panel`** entity with UI Config Flow, automatic ESPHome entity discovery, 2 Hz blink detection (`off` / `on` / `blinking`), configurable arm/disarm key templates, and the `micron_alarm.send_keys` service.
2. An auto-registered **interactive MX-900 Lovelace keypad card** (`custom:micron-mx900-card`) faithfully modeled on the physical Micron MX-900 keypad (supporting both **8-zone** `1–8` / `A B` and **16-zone** `1–16` / `A B C D` LCD layouts, live AC/Fault/Bell/Moon/Lock icons, backlit interactive keys `1–9`, `*`, `0`, `#`, `F1–F3`, and a visual card editor):

```yaml
type: custom:micron-mx900-card
entity: alarm_control_panel.micron_alarm
```

See [`custom_components/micron_alarm/README.md`](custom_components/micron_alarm/README.md) for HACS/manual installation and configuration instructions.

![HA Entities](ha-entities.png)