# Micron MX-900 Standalone Panel Emulator & Protocol Tester

Standalone **ESP8266 / ESP8285** firmware (no ESPHome, no third-party libraries, fits comfortably in **1 MB flash**) and **BC182** hardware interface to emulate both **8-zone (24-bit / Z8020C)** and **16-zone (40-bit / Z16040C)** Micron alarm panels on the bench directly into a disconnected **MX-900** (or MX-1610 / MX-800 / MX-600) keypad.

## Features
- **Live 24-bit (8-Zone) / 40-bit (16-Zone) switching** via built-in offline Web UI (`http://192.168.4.1`) or USB serial (`115200` baud).
- **Hardware Timer1 (`FRC1`) bus engine** running in `IRAM_ATTR` for microsecond-accurate `215 µs LOW / 305 µs HIGH` waveforms with zero Wi-Fi jitter.
- **16-bit / 32-bit interactive bit grid** with **3 states per bit** (`OFF` → `ON` → `BLINK`), direct hex input, and a **1-bit Auto-Walker** for systematic reverse-engineering.
- **40-bit 4-subframe control** (`byte[2] & 0xC0`: `10 → 01 → 11 → 00`): mirror one 32-bit value across all 4 subframes, edit all 4 subframes independently, or drive raw 32 bits manually.
- **Live Keypad RX Monitor** (bits 0–7) decoding every MX-900 key (`1–9`, `*`, `0`, `#`, `F1–F3`, and two-key combos `*+#`, `1+3`, `4+6`).
- **One-click RX hardware toggle** supporting either **Option A (`Q3` BC182 active RX)** or **Option B (passive 2-resistor divider)** with the exact same firmware.
- **Built-in presets** from the real Z16040C `.lac` captures (`Standby`, `Standby Z5+Z15`, `Alarming 4-SF`, `Prog Address`, `Prog Addr 400`) and 8-zone Z8020C states.

---

## Hardware Schematic

![MX-900 Tester Schematic](schematic.png)

Vector version: [schematic.svg](schematic.svg)

### Bill of Materials (BOM)
| Ref | Component | Value / Spec | Qty | Purpose |
|---|---|---|---:|---|
| `U1` | Wemos D1 Mini | ESP8266 / ESP8285 (1 MB flash) | 1 | Panel emulator & Web UI (powered via USB 5 V) |
| `Q1, Q2` | NPN Transistor | **BC182** (TO-92) | 2 | Open-collector 12 V `CLOCK` & `DATA` drivers |
| `R1, R4` | Resistor | `2.2 kΩ` (¼ W) | 2 | Base resistors for `Q1`, `Q2` |
| `R3, R6` | Resistor | `2.2 kΩ` (¼ W) | 2 | `+12 V` bus pull-ups for `BUS_CLK`, `BUS_DAT` |
| `R2, R5` | Resistor | `10 kΩ` (¼ W) | 2 | Base-emitter pulldowns for `Q1`, `Q2` (boot safety) |
| **Option A RX** | | *(Recommended — `RX: Q3 BC182` in Web UI)* | | *Rail-to-rail `0.1 V / 3.3 V` swing, safe up to 15 V* |
| `Q3` | NPN Transistor | **BC182** (TO-92) | 1 | Active inverting `BUS_DAT` → `D2` level shifter |
| `R7` | Resistor | `47 kΩ` (¼ W) | 1 | `BUS_DAT` → `Q3` base resistor |
| `R8, R9` | Resistor | `10 kΩ` (¼ W) | 2 | `Q3` B-E pulldown + `+3V3` collector pull-up |
| **Option B RX** | | *(Alternative — `RX: Divider` in Web UI)* | | *Matches main schematic; build EITHER A or B* |
| `R7b` | Resistor | `33 kΩ` *(alt: `10 kΩ`)* (¼ W) | 1 | Top divider resistor (`BUS_DAT` → `D2`) |
| `R8b` | Resistor | `10 kΩ` *(alt: `3.3 kΩ`)* (¼ W) | 1 | Bottom divider resistor (`D2` → `GND`) |

> **Why no BC212 (PNP)?**
> Both `CLOCK` and `DATA` on the Micron bus are **open-collector active-low**. Using a high-side PNP transistor on `DATA` would short-circuit whenever the MX-900 pulls `DATA` low during a keypress (bits 0–7). At ~2 kHz bit rate, `BC182` + `2.2 kΩ` pull-up gives a `~0.2 µs` rising edge with zero risk of bus contention.

### Transistor Pinout Warning (`BC182` vs. `BC182L`)
Looking at the **flat face** of the TO-92 package with leads pointing **down**:
- **`BC182`** (no `L` suffix): **Pin 1 = Collector (C), Pin 2 = Base (B), Pin 3 = Emitter (E)**
- **`BC182L`** (with `L` suffix): **Pin 1 = Emitter (E), Pin 2 = Collector (C), Pin 3 = Base (B)**

Double-check the marking printed on your transistors before soldering!

### Wiring Summary
| Wemos D1 Mini | Signal | Connects To | MX-900 Wire Color |
|---|---|---|---|
| `D1` (`GPIO5`) | `CLK_OUT` | `R1 (2.2 kΩ)` → `Q1` base → `Q1` collector → `BUS_CLK` | **Blue** (`CLOCK`) |
| `D5` (`GPIO14`) | `DATA_OUT` | `R4 (2.2 kΩ)` → `Q2` base → `Q2` collector → `BUS_DAT` | **Yellow** (`DATA`) |
| `D2` (`GPIO4`) | `DATA_IN` | `Q3` collector (**Option A**) *or* `R7b`/`R8b` midpoint (**Option B**) | *(from Yellow)* |
| `3V3` | `+3.3 V` | `R9 (10 kΩ)` (**Option A** only) | — |
| `GND` | `GND` | Common ground with 12 V bench supply & MX-900 | **Black** (`GND`) |
| *(External 12 V)* | `+12 V` | `R3`, `R6` pull-ups & MX-900 power (≥ 200 mA) | **Red** (`+12 V`) |

> **Safety:** Disconnect the MX-900 completely from any live alarm panel before bench testing. Power the Wemos D1 Mini via USB 5 V and tie its `GND` to the 12 V bench supply `GND`. Never connect `+12 V` to the Wemos `5V` or `3V3` pins.

---

## Compile & Upload on Debian / Ubuntu Linux

### Option 1: Command Line with `arduino-cli` (Recommended — No GUI Needed)

#### 1. Install dependencies and `arduino-cli`
```bash
sudo apt-get update
sudo apt-get install -y curl python3 python3-serial git

# Install arduino-cli into /usr/local/bin
curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sudo BINDIR=/usr/local/bin sh
arduino-cli version
```

#### 2. Grant serial port permissions (one-time)
```bash
sudo usermod -aG dialout "$USER"
```
Log out and back in (or run `newgrp dialout` in your current shell) so `/dev/ttyUSB0` is accessible without `sudo`.

#### 3. Install the ESP8266 Arduino core
```bash
arduino-cli config init --overwrite
arduino-cli config add board_manager.additional_urls \
  https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli core update-index
arduino-cli core install esp8266:esp8266
```

#### 4. Clone (or pull) the `work` branch
```bash
git clone -b work https://github.com/schneemaier/esphome-micron-alarm.git
cd esphome-micron-alarm
```
*(Optional: copy `mx900-tester/wifi_secrets.h.example` to `mx900-tester/wifi_secrets.h` — git-ignored — to configure home Wi-Fi `WIFI_STA_SSID` / `WIFI_STA_PASS` without dirtying tracked files. By default it creates its own Wi-Fi AP.)*

#### 5. Compile for 1 MB Flash Wemos D1 Mini
Many 1 MB Wemos D1 Mini boards use an **ESP8285 (`d1_mini_lite`)** which requires `DOUT` flash mode. The `d1_mini_lite` board profile compiles with `DOUT` and **1 MB flash (no FS)**, which boots cleanly on **both** ESP8285 and 1 MB ESP8266EX boards:

```bash
arduino-cli compile \
  --fqbn esp8266:esp8266:d1_mini_lite:eesz=1M,xtal=80 \
  mx900-tester
```

*(Alternative FQBN if your board is a generic 1 MB ESP8266EX module: `esp8266:esp8266:generic:xtal=80,FlashFreq=40,FlashMode=dout,eesz=1M`.)*

#### 6. Find the USB serial port and upload
Plug the Wemos D1 Mini into USB and check its port (usually `/dev/ttyUSB0` for CH340/CP2102):
```bash
ls -l /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
```
Upload the compiled firmware:
```bash
arduino-cli upload \
  -p /dev/ttyUSB0 \
  --fqbn esp8266:esp8266:d1_mini_lite:eesz=1M,xtal=80 \
  mx900-tester
```

#### 7. View serial output (optional)
```bash
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=115200
```

---

### Option 2: Arduino IDE (GUI)
1. In Arduino IDE → **File → Preferences → Additional Boards Manager URLs**, add:
   `https://arduino.esp8266.com/stable/package_esp8266com_index.json`
2. In **Tools → Board → Boards Manager**, install **esp8266 by ESP8266 Community**.
3. Open `mx900-tester/mx900-tester.ino`.
4. Select **Tools → Board → ESP8266 Boards → LOLIN(WEMOS) D1 mini Lite**, **Flash Size: `1MB (FS:none OTA:~502KB)`**, **CPU Frequency: `80 MHz`**.
5. Pick `/dev/ttyUSB0` under **Tools → Port** and click **Upload**.

---

## Bench Testing Guide

1. **Power check:** Before connecting the MX-900, verify with a multimeter that `BUS_CLK` and `BUS_DAT` idle at `~11.5–12.0 V` (when TX is paused) and that `D2` stays `≤ 3.3 V`.
2. **Connect to Web UI:**
   - Join Wi-Fi **`Micron-MX900-Tester`** (password **`micron1234`**).
   - Open **`http://192.168.4.1`** in your browser.
3. **Select your RX circuit:**
   - Click **`RX: Q3 BC182`** (Option A) or **`RX: Divider`** (Option B).
   - Press keys on the MX-900 (`1–9`, `*`, `0`, `#`, `F1–F3`, `*+#`, `1+3`, `4+6`) and confirm the hex code and key label appear in **Keypad RX Monitor**.
4. **Verify 8-Zone (24-bit) operation:**
   - Switch to **`24-bit (8-Zone Z8020C)`**.
   - Click presets (`Standby (Mains M)`, `Armed A + B`, `Night Armed`, `All Zones 1–8 ON`, `Zones 1–8 Blink`) and confirm the MX-900 LCD icons and buzzer match.
5. **Decode 16-Zone (40-bit) operation:**
   - Switch to **`40-bit (16-Zone Z16040C)`**.
   - Click **`Standby Z5+Z15 (.lac)`** and **`All 16 Zones ON`** to verify Zones 1–16 and the Power icon.
   - Keep `Keep Base Hex = 00200000` (Power icon ON) checked and use **Bit-Walker (`Next Bit` / `Auto-Walk`)** across `Byte 1` (`b31..b24`) and `Byte 2` (`b21..b16`) while toggling the MX-900's rear DIP switches (`1–4`) to map every remaining partition, icon, and buzzer bit.
   - Switch between **`Auto (Mirror All)`**, **`Auto (Edit 4 SFs)`**, and **`Manual Raw 32b`** to observe how the MX-900 handles the 4 subframes (`10 → 01 → 11 → 00`).
