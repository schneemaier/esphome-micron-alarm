# ESPHome Micron Alarm

ESPHome custom component, Home Assistant integration (with interactive MX-900 Lovelace card), and standalone ESP8266 bench/programming tools for interfacing **Micron** alarm panels (**SCORPION** series) using a standard 80 MHz **ESP8266 (Wemos D1 Mini)**.

## Current Status & Supported Panels

| Panel Family | Frame Format | Status |
|---|---|---|
| **8-Zone** (`Micron SCORPION Z8020C` / Z4120C / Z6020C) | 24-bit (8-bit cmd + 16-bit status, ~32 ms/frame) | **Verified working** — auto-detection, Zones 1–8, Partitions A/B, 3-state (`OFF` / `ON` / `BLINKING` @ 2 Hz) indicators, `alarm` & `fault` detection, bidirectional keypad reading & arm/disarm |
| **16-Zone** (`Micron SCORPION Z16040C`) | 40-bit (12-bit keypad cmd+DIP mask + 28-bit panel status, ~25 ms/frame, 4 partition subframes) | **Verified working** — 40-bit auto-detection, 4-partition subframe aggregation (`00`=A, `10`=B, `01`=C, `11`=D), Zones 1–16, per-partition Armed (`zoneA`–`zoneD`), Alarm Bell (`alarm`), System Fault (`fault`), Night Armed (`night`), AC/Power (`m`) & On-Battery (`battery`), Keypad Beeps (`beepA`–`beepD`), 10-cycle blink detection, 4-subframe `Status` display, and full arm/disarm with configurable persistent 4-bit DIP/partition mask (`C8..C11`) |

### What's in This Repository

| Folder | Description |
|---|---|
| [`components/micron/`](components/micron/) | ESPHome external component (tested with **ESPHome 2026.12+** on ESP8266 Arduino). Uses a **single interrupt pin (`clock_pin` with `INTERRUPT_ANY_EDGE`)** — no second clock pin is required. |
| [`custom_components/micron_alarm/`](custom_components/micron_alarm/) | HACS-compatible **Home Assistant custom integration** (`alarm_control_panel`) with an auto-registered interactive **MX-900 Lovelace SVG card** (`custom:micron-mx900-card`) supporting both 8-zone and 16-zone LCD layouts. |
| [`mx900-tester/`](mx900-tester/) | Standalone 1 MB ESP8266 **MX-900 Panel Emulator & Protocol Tester** (zero external libraries, Web UI + Serial console) for bench testing a disconnected MX-900 keypad in both 24-bit and 40-bit modes, including dual-edge RX capture (`C0..C7` + `C8..C11`). |
| [`micron-8z-16z-programmer/`](micron-8z-16z-programmer/) | Standalone 1 MB ESP8266 **8-Zone (`Z8020C`) & 16-Zone (`Z16040C`) Settings Programmer** — auto-detects 24-bit/40-bit buses, reads/exports all settings (`178` 8-zone / `396` 16-zone) to CSV, writes factory defaults or CSV configs, and runs non-programming utilities (event history, tamper/faults recall, clock, auto-arm/disarm, quick controls). |

---

## Hardware Schematics (Rev 1.0 & Rev 2.0)

Two hardware board revisions are supported by the same firmware using the `board_revision` configuration option:

| Board Revision | `CLOCK` / `DATA` Input Stage | 8-Bit I2C Port Expander (`PCF8574`) | YAML `board_revision` | Schematic Files |
|---|---|---|---|---|
| **Rev 2.0** *(Recommended)* | **Active NPN inverter** (`Q3`/`Q4` `BC182` / `2N2222`, `22 kΩ / 10 kΩ / 4.7 kΩ`) — `~2.1 V` noise threshold, `< 1 µs` edges; **optional passive `10 kΩ / 3 kΩ` divider fallback** shown in dashed Option B | **Optional** `PCF8574` (`0x20`) / `PCF8574A` (`0x38`) on `D7` (`SDA`) / `D3` (`SCL`) with **8× `1N4148` diode-protected inputs (`IN1–IN8`)**, runtime auto-detected at boot | `rev2` *(or `rev2_passive` if using passive divider fallback)* | [Schematic-rev2.svg](Schematic-rev2.svg) · [Schematic-rev2.png](Schematic-rev2.png) · [Schematic-rev2.pdf](Schematic-rev2.pdf) |
| **Rev 1.0** *(Legacy)* | Passive voltage dividers (`10 kΩ / 3 kΩ`, non-inverting) | None | `rev1` *(default)* | [Schematic-rev1.png](Schematic-rev1.png) · [Schematic-rev1.pdf](Schematic-rev1.pdf) |

### Board Rev 2.0 Schematic (Active Bus Inputs + Passive Fallback + Optional 8-Ch Expander)

![Schematic Rev 2.0](Schematic-rev2.png)

Vector & PDF versions: [Schematic-rev2.svg](Schematic-rev2.svg) | [Schematic-rev2.pdf](Schematic-rev2.pdf)

### Board Rev 1.0 Schematic (Passive Dividers, No Port Expander)

<details>
<summary>Show Rev 1.0 Schematic (Passive Dividers)</summary>

![Schematic Rev 1.0](Schematic-rev1.png)

PDF version: [Schematic-rev1.pdf](Schematic-rev1.pdf)

</details>

### Wemos D1 Mini Pinout

| Wemos D1 Mini Pin | Config Key | Notes |
|---|---|---|
| `D1` (`GPIO5`) | `clock_pin` | Single `ANY_EDGE` interrupt pin (`inverted: false` on `rev2`; `inverted: true` on `rev1` / `rev2_passive` — set automatically by `board_revision`) |
| `D2` (`GPIO4`) | `data_in_pin` | Bus data input (`inverted: false` on `rev2`; `inverted: true` on `rev1` / `rev2_passive` — set automatically by `board_revision`) |
| `D5` (`GPIO14`) | `data_out_pin` | Open-collector NPN driver (`Q1`) to pull `DATA` low |
| `D6` (`GPIO12`) | `siren_in_pin` *(optional, `inverted: true`)* | Siren status input |
| `D8` (`GPIO15`) | `siren_out_pin` *(optional)* | Siren output control (`Q2`) |
| `D7` (`GPIO13`) | `i2c.sda` *(optional, Rev 2.0)* | I2C `SDA` to optional `PCF8574` / `PCF8574A` (`4.7 kΩ` pull-up to `3.3 V`) |
| `D3` (`GPIO0`) | `i2c.scl` *(optional, Rev 2.0)* | I2C `SCL` to optional `PCF8574` / `PCF8574A` (`4.7 kΩ` pull-up to `3.3 V` — keeps `GPIO0` HIGH at boot even if all 8 panel outputs `IN1–IN8` are LOW!) |
| `A0` (`ADC0`) | Voltage sensor *(optional)* | `300 kΩ / 100 kΩ` divider for `+13 V` bus / battery sense |

> **Optional 8-Channel `PCF8574` Diode Inputs (`output1`–`output8`):** Each channel `P0–P7` uses a reverse-blocking `1N4148` diode (cathode toward the external `H2` terminal), a `10 kΩ` pull-up to `3.3 V`, and a `100 nF` EMI filter capacitor (`BAT85` Schottky may be substituted as an optional drop-in). This safely reads both open-collector-to-GND and `0 V / 12 V` Micron panel outputs (`OUT1–OUT2` on 8-zone `Z8020C`, `OUT1–OUT4` on 16-zone `Z16040C`, plus spare 12 V-safe AUX inputs on the remaining channels). If the `PCF8574` is **not installed**, firmware auto-detects its absence at boot and continues normally with zero errors or false-`ON` readings.

---

## Bus Protocol Notes

Physical `CLOCK` idles **HIGH (~12–13.8 V)** and `DATA` is open-collector **active-LOW** (so passive dividers on `rev1` / `rev2_passive` use `inverted: true`, whereas the hardware-inverting `Q3`/`Q4` NPN input stages on `rev2` use `inverted: false` — handled automatically by `board_revision`). The two directions use opposite clock phases:

1. **Keypad → Panel (`C0..C7` on 8-zone; `C0..C11` on 16-zone):**
   - Cycle `C0` falling edge is the start pulse (`bit 7 = 0`).
   - Keypad (or ESPHome) drives the 7 key scan bits (`0x40` down to `0x01`) on **physical rising edges `R0..R6`**.
   - **8-Zone (24-bit):** Releases `DATA` on **`R7`** and transmits each keypress in **2 consecutive frames** (`~65 ms`).
   - **16-Zone (40-bit):** Continues driving the **4-bit DIP/partition mask** (`C8..C11`, `byte[1]` bits `7..4`: `C8`=DIP 4/Part D, `C9`=DIP 3/Part C, `C10`=DIP 2/Part B, `C11`=DIP 1/Part A) on **physical rising edges `R7..R10`** and releases `DATA` on **`R11`**. Each keypress is transmitted in **8 consecutive frames** (`~202 ms`, 2 full 4-subframe cycles) so the panel validates both the key code and the keypad's authorized partitions.
   - Panel (and ESPHome) samples keypad bits on **physical falling edges** (`F1..F7`, plus `F8..F11` on 16-zone). An ISR ring buffer captures rapid repeated digits (e.g. `2 2`) without drops.
2. **Panel → Keypad (`C8..C23` on 8-zone; `C12..C39` on 16-zone):**
   - Panel updates status bits on **physical falling edges**; keypad and ESPHome sample them on **physical rising edges**.
   - **8-Zone (`Z8020C`) 3-state decoding:** Every state repeats twice consecutively; blinking indicators toggle 2 frames ON / 2 frames OFF. The component applies a 3-frame majority noise filter and drives blinking `binary_sensor` entities synchronously at **2 Hz** (`250 ms` ON / `250 ms` OFF). Active `alarm` is detected when Zone A or Zone B blinks alongside an alarming zone (distinguishing alarm from Programming Data Mode); a blinking Mains LED (`M`) sets `fault`. `b7` (`0x0080`, `beepA` / legacy `beep3`) is Partition A's beeper and `b15` (`0x8000`, `beepB` / legacy `beep1`) is Partition B's beeper.
   - **16-Zone (`Z16040C`) 4-partition subframes:** 40-bit frames with ~4.46 ms inter-frame gap; `byte[2] & 0xC0` (`b23`–`b22`) selects the partition subframe (`00` = Partition A, `10` = Partition B, `01` = Partition C, `11` = Partition D), cycling `B → C → D → A` every ~100 ms:
     - `b31`–`b28` (`0xF0000000`, `C8..C11`): Keypad → Panel 4-bit DIP/partition mask (`b31`=DIP 4/Part D, `b30`=DIP 3/Part C, `b29`=DIP 2/Part B, `b28`=DIP 1/Part A).
     - `b27`–`b24` (`0x0F000000`, `C12..C15`): Panel → Keypad per-partition beepers (`b24`=Beep A, `b25`=Beep B, `b26`=Beep C, `b27`=Beep D — constant tone while ON; panel pulses patterns).
     - `b21` (`0x00200000`): AC / Power plug (`m`; blinking = on battery / AC fail → `battery`).
     - `b20` (`0x00100000`): Bell / Alarm active (`alarm`, animates bell clapper & lock icon on MX-900).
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
esp8266:
  board: d1_mini
  restore_from_flash: true   # Required for persisting partition switch changes across reboots

# Optional (Rev 2.0): I2C bus for auto-detected PCF8574 / PCF8574A 8-channel input expander.
# Safe to keep even if no expander is installed (Rev 1.0 boards may also omit this block).
i2c:
  id: bus_i2c
  sda: D7
  scl: D3
  scan: false

micron:
  id: alarm1
  board_revision: rev2       # rev1 (passive, default) | rev2 (active NPN) | rev2_passive (Rev 2 passive fallback)
  clock_pin: D1
  data_in_pin: D2
  data_out_pin: D5
  siren_in_pin:       # optional
    number: D6
    inverted: true
  siren_out_pin: D8   # optional
  i2c_id: bus_i2c            # optional (auto-probes 0x20, falls back to 0x38 for PCF8574A)
  expander_address: 0x20     # optional (default: 0x20)
  expander_inverted: true    # optional (default: true — active-LOW diode inputs)
  update_interval: 60s

  # 16-zone Z16040C virtual DIP 1-4 partition mask (default: [A, B, C, D] = 0x0F).
  # Accepts a list ([A, B]), string ("AB"), or 4-bit integer (0..15). Ignored on 8-zone panels.
  keypad_partitions: [A, B, C, D]

  # Optional config switches to toggle 16-zone partitions live from the ESPHome Web UI
  # or Home Assistant. Changes are synced to flash immediately and persist across reboots.
  keypad_partition_a:
    name: "Keypad Partition A (DIP 1)"
  keypad_partition_b:
    name: "Keypad Partition B (DIP 2)"
  keypad_partition_c:
    name: "Keypad Partition C (DIP 3)"
  keypad_partition_d:
    name: "Keypad Partition D (DIP 4)"

  connected:
    name: "Alarm Connected"
  expander_connected:        # optional diagnostic sensor (ON when PCF8574/PCF8574A detected)
    name: "Alarm Expander Connected"
  zoneA:
    name: "Alarm Partition A Armed"
  zoneB:
    name: "Alarm Partition B Armed"
  # zoneC / zoneD available for 16-zone panels
  m:
    name: "Alarm AC Mains"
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
  # ... zone2..zone8 (and zone9..zone16 for 16-zone panels)
  output1:                   # optional PCF8574 inputs output1..output8 (OUT1-4 + AUX)
    name: "Alarm Output 1"
  output2:
    name: "Alarm Output 2"
  # ... output3..output8
  siren:
    name: "Siren Status"
  keypad:
    name: "Keypad"         # Last 20 pressed keys in readable format (e.g. "6 8 2 2 6 8 #")
  keypadhex:
    name: "Keypad Hex"     # Last 20 pressed keys in hex (e.g. "0x14 0x22 ...")
  status:
    name: "Status"
```

### Built-in MX-900 ESPHome Web UI

When `web_server:` is enabled, the component automatically registers an embedded, 100% offline **MX-900 Web UI** (~13.9 KB gzipped in `PROGMEM`, compared to ~78 KB for ESPHome's built-in v3 `local: true` bundle — keeping total ESP8266 flash usage well below 50%):

- **Top-left:** Authentic interactive **MX-900 Keypad** with live 2×8 LCD (`Zones 1–16`, AC/Battery plug, Fault `!`, animated ringing Bell, Night Moon, Open/Closed/Alarm Padlock, 2×2 `A/B/C/D` partition grid), working backlit keypad buttons (`1–9`, `*`, `0`, `#`, `F1–F3`), quick key-sequence box, and recent keypad history (`TXT` / `HEX`).
- **Top-right:** **OTA Firmware Update** panel (drag-and-drop `.bin` flashing via `POST /update` with live progress bar and automatic reconnect), persistent **16-Zone Keypad Partitions (DIP 1–4)** toggles + Reset (hidden in 8-zone mode), live **Expander Inputs (`IN1–IN8`)** card (automatically shown only when a `PCF8574`/`PCF8574A` is detected), and live bus/hardware diagnostics.
- **Bottom (full width):** Real-time color-coded **ESPHome Logs** console streamed via `/events` SSE with search filter, auto-scroll, pause, clear, copy, and `.log` download.

To serve the MX-900 Web UI directly at `http://<device-ip>/` (with zero external internet requests) and enable browser OTA updates:

```yaml
ota:
  - platform: esphome
  - platform: web_server

web_server:
  version: 3
  port: 80
  js_url: "/micron/ui.js"
  css_url: ""
```

- Even without changing `js_url:` / `css_url:`, the MX-900 UI is always available at `http://<device-ip>/micron`.
- Respects `web_server: auth:` automatically via ESPHome's `WebServerBase` middleware.
- To omit the ~12 KB asset from flash entirely, set `web_ui: false` under `micron:`.

### Reconfiguring 16-Zone Partitions via ESPHome Web UI

On 16-zone panels, the `keypad_partition_a` .. `keypad_partition_d` switches (and the DIP 1–4 toggles in the MX-900 Web UI) act like the 4 DIP switches on the back of a physical MX-900 keypad:
- Toggling any switch in the **ESPHome Web UI** (or Home Assistant) immediately updates the transmitted `C8..C11` partition mask and flushes it to flash (`restore_from_flash: true`), so your selection survives reboots and power loss.
- Calling `id(alarm1).reset_partition_mask()` (or clicking **Reset** in the MX-900 Web UI / **Reset Keypad Partitions** in [`example-config.yaml`](example-config.yaml)) restores and saves the YAML `keypad_partitions:` default.
- You can also set the full 4-bit mask programmatically via `id(alarm1).set_partition_mask(0x0F)`.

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

See [`example-config.yaml`](example-config.yaml) for a complete ready-to-flash configuration including the embedded **MX-900 Web UI**, **Web Server OTA**, **16-Zone Keypad Partitions (DIP 1–4)** switches + Reset button, a **Keypad Command** text input box, and all **15 individual keypad buttons** (`1–9`, `*`, `0`, `#`, `F1`, `F2`, `F3`).

---

## Standalone MX-900 Bench Emulator (`mx900-tester/`)

To verify 8-zone (24-bit) and 16-zone (40-bit) icons, subframes, buzzer tones, and keypad DIP-switch transmission directly on a disconnected **MX-900** keypad without needing an alarm panel or ESPHome, see [`mx900-tester/README.md`](mx900-tester/README.md).

It provides:
- A standalone Arduino-ESP8266 sketch (`mx900-tester/mx900-tester.ino`) that fits in **1 MB flash** (`~29%` flash, zero third-party libraries) with an offline Web UI (`http://192.168.4.1`) for 24-bit / 40-bit mode switching, 16/32-bit `OFF/ON/BLINK` toggling, 4-subframe editing, a 1-bit Auto-Walker, and live dual-edge keypad RX decoding (`C0..C7` + 40-bit `C8..C11`).
- Electrical schematic ([`mx900-tester/schematic.svg`](mx900-tester/schematic.svg) / [`mx900-tester/schematic.png`](mx900-tester/schematic.png)) using **BC182** NPN transistors (with both active `Q3` and passive resistor-divider RX options).
- Step-by-step **Debian / Ubuntu Linux** compile and upload instructions via `arduino-cli`.

---

## Standalone 8-Zone & 16-Zone Settings Programmer (`micron-8z-16z-programmer/`)

For both **`Micron SCORPION Z8020C`** (8-zone, 24-bit) and **`Micron SCORPION Z16040C`** (16-zone, 40-bit) panels, [`micron-8z-16z-programmer/`](micron-8z-16z-programmer/) provides a standalone 1 MB ESP8266 Web UI tool (zero external libraries) to:
- Auto-detect 24-bit (8-zone) vs. 40-bit (16-zone) buses with live zone/status LEDs and configurable 16-zone `DIP 1–4` partition checkboxes.
- Read and export all programming locations (`178` on 8-zone / `396` on 16-zone) to CSV.
- Restore factory defaults (with optional dialer disable and installer-code/lockout protection) or batch-program settings from a user-uploaded CSV.
- Run non-programming utilities without entering programming mode: event history (`80#` / `*80`), tamper recall (`*81`), system faults (`89#` / `*83`), clock (`Hold-6` / `*50`), auto-arm (`Hold-7` / `*51`), auto-disarm (`*52`), abort dialer (`Hold-0` / `*59`), and quick standby controls.

---

## Home Assistant Integration & MX-900 Lovelace Card

This repository includes a **Home Assistant Marketplace** custom integration (also compatible with legacy HACS on HA `< 2026.11`) in [`custom_components/micron_alarm/`](custom_components/micron_alarm/) that wraps your ESPHome Micron device into:

1. A native **`alarm_control_panel`** entity with UI Config Flow, automatic ESPHome entity discovery, `disarmed` / `arming` / `armed_away` / `armed_night` / `pending` / `triggered` states, 2 Hz blink detection (`off` / `on` / `blinking`), configurable arm/disarm key templates, and the `micron_alarm.send_keys` service.
2. An auto-registered **interactive MX-900 Lovelace keypad card** (`custom:micron-mx900-card`) faithfully modeled on the physical Micron MX-900 keypad (shared 2×8 LCD screen for both **8-zone** and **16-zone** panels, live AC/Fault/Bell/Moon/Lock icons, animated bell clapper, backlit interactive keys `1–9`, `*`, `0`, `#`, `F1–F3`, and a visual card editor):

```yaml
type: custom:micron-mx900-card
entity: alarm_control_panel.micron_alarm
```

See [`custom_components/micron_alarm/README.md`](custom_components/micron_alarm/README.md) for **Home Assistant Marketplace** (`Settings → Marketplace → Add from link`) and manual installation instructions.

![HA Entities](ha-entities.png)