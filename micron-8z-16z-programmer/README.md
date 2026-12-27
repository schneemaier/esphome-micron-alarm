# Micron 8-Zone (Z8020C) & 16-Zone (Z16040C) Standalone Settings Programmer

Standalone **Arduino ESP8266** firmware (no ESPHome, no third-party libraries, fits in **1 MB or 4 MB flash**) with an offline Web UI to **auto-detect, read, export to CSV, factory-reset, and write settings** on both **8-zone (`Z8020C` / `Z6020C` / `Z4120C`, 24-bit bus)** and **16-zone (`Z16040C`, 40-bit bus)** Micron SCORPION alarm panels directly over the 4-wire keypad bus.

## Features

### Auto-Detection & Live Bus Monitor
- Automatically locks onto **24-bit (`Z8020C` 8-zone)** or **40-bit (`Z16040C` 16-zone)** frames (and auto-resets if hot-swapped between panels).
- Live Zone LED monitor (`1–8` on 8-zone; `1–16` on 16-zone) plus real-time panel status icons (`S1/A`, `AC`, `S2/B`, `BAT` on 8-zone; Partitions `A–D`, `AC`, `FAULT`, `BELL`, `NIGHT` on 16-zone).
- **16-Zone Keypad Partitions (`DIP 1–4`):** Checkboxes in the Web UI configure the 4-bit MX-900 partition mask transmitted on cycles `C8..C11` (`0xF` = all 4 partitions `A–D` by default).
- **Offline Preview Mode:** When disconnected from a bus, toggle between **8-Zone (`Z8020C`)** and **16-Zone (`Z16040C`)** in the header to inspect tables or download default CSV templates for either panel.

### Panel Utilities (No Programming Mode Required)
Available directly from the Web UI without entering Installer Programming Mode:

| Utility | 8-Zone (`Z8020C`) | 16-Zone (`Z16040C`) |
|---|---|---|
| **Alarm Event History** (up to 128 events + CSV export) | `80#` (Zones 1–8) | `*80` (Zones 1–16) |
| **Zone Tamper Recall** | — | `*81` (Zones 1–16) |
| **System Status / Faults Recall** | `89#` (LEDs 1–7) | `*83` (LEDs 1–8, incl. Duress) |
| **Set Panel Clock (24h)** | `[Hold-6] <Master> # <HHMM> #` | `*50 <Master> # <HHMM> #` |
| **Set / Disable Auto-Arm Time** | `[Hold-7] <Master> # <HHMM> #` | `*51 <Master> # <HHMM> #` |
| **Set / Disable Auto-Disarm Time** | — | `*52 <Master> # <HHMM> #` |
| **Abort Dialer / Clear Queue** | `[Hold-0] <Master> #` | `*59 <Master> #` |
| **Quick Standby Controls** | `7#`, `99#`, `71#`/`72#`, `1#`/`2#`, `81#`/`82#`, `91#`/`92#`, `<Code>#` | `*77`, `*00`, `*71`–`*74`, `1#`–`4#`/`9#`, `*91`–`*94`, `*96`–`*99`, `<Code>#` |

*(Panic/Fire/Medical triggers are intentionally omitted for safety.)*

### Installer Programming Mode (Settings Backup, Defaults & CSV)
- **Administrator Password Required:**
  - **8-Zone (`Z8020C`):** 4-digit Installer Code (`Loc 160`, default `0000`), enters via `<code> # #`, verifies `S1` solid (`Address Mode`) and `S1` blinking (`Data Mode`).
  - **16-Zone (`Z16040C`):** 2–8 digit Installer Code (`Loc 300`, default `0000`), enters via `<code> #`, verifies `AC=OFF & Fault=OFF` (`Address Mode`) and `AC=OFF & Fault=ON` (`Data Mode`).
- **Read All Settings & Export CSV:**
  - **8-Zone:** Reads all **178** Z8020C addresses (`0`–`482`) and exports `micron_8zone_settings.csv`.
  - **16-Zone:** Reads all **396** Z16040C addresses (`1`–`661`) and exports `micron_16zone_settings.csv`.
  - Streams each decoded value and raw LED bitmask live to the Web UI table as locations are read.
- **Write Built-in Factory Defaults:** Resets every mapped location to the manual's factory defaults with optional readback verification.
- **Write Defaults / Settings from User CSV:** Upload an exported or hand-edited CSV file (drag-and-drop or file picker), review live diffs, and choose **Write Defaults Based on CSV (All)** or **Write Only CSV Rows**.
- **Safety Protections:**
  - **Preserve Installer Code** enabled by default (`Loc 160` on 8-zone / `Loc 300` on 16-zone).
  - **Disable Phone Dialer on Defaults** enabled by default (`Loc 361` erased on 8-zone; `Loc 18 = 0` and `Loc 40` / `Loc 46` erased on 16-zone) so panels without a phone line do not click the dialer relay.
  - **Factory-Reset Lockout Guard:** Prevents clearing `Loc 410` LED 3 on 8-zone or setting `Loc 661` LED 4 on 16-zone unless explicitly unlocked in Advanced settings.
  - **STOP / Exit** button aborts any active job and cleanly returns to Standby (`*` or `* * *`).
- **Diagnostics & Calibration:** **Single-Address Probe Read/Write** (reports raw 16-bit zone LEDs and full bus word), live physical keypad sniffer (including 16-zone `C8..C11` DIP mask), adjustable key gap / settle / hold timing, and editable hex scan codes for two-key combinations (`1+3`, `*+0`..`*+5`).

---

## Hardware Wiring

Uses the **exact same Wemos D1 Mini interface circuit** as the main ESPHome schematic ([`../Schematic.png`](../Schematic.png)):

| Wemos D1 Mini Pin | Signal | Polarity | Notes |
|---|---|---|---|
| `D1` (`GPIO5`) | `CLOCK` | `inverted: true` | Single `CHANGE` (`ANY_EDGE`) interrupt pin (via voltage divider) |
| `D2` (`GPIO4`) | `DATA_IN` | `inverted: true` | Bus data read (via voltage divider) |
| `D5` (`GPIO14`) | `DATA_OUT` | non-inverted | Open-collector NPN driver pulling `DATA` low |
| `GND` | `GND` | — | Common ground with alarm panel |

> **Important:** Ensure the alarm panel is **disarmed** before starting any read or write operation, and keep physical keypads untouched while a job is running.
>
> **8-Zone Siren Output Caution (`Loc 426` LED 4):** Check Location `426` LED 4 before writing factory defaults on Z8020C if your panel drives **8 Ω horn speakers** vs. a **12 V self-driven siren**. Always run **Read All Settings → Download CSV** first as a backup!

---

## CSV File Format

Exported and downloadable template CSVs use 7 columns:

```csv
address,type,length,name,value,default_value,raw_leds
1,HEX,20,"Phone 1 Number",,,-
18,HEX,1,"Last Phone # for Reporting (0=Off)",0,0,0x00
300,HEX,8,"Installer Code",0000,0000,0x00;0x00;0x00;0x00;..
400,LED,1,"User 1 Partitions (A-D)",1,1,0x01
467,LED,1,"Zone 1 Options A (LED 1-8)",126,126,0x23
605,HEX,1,"Area A Exit Delay (x10s)",6,6,0x06
661,LED,1,"System Options (LED1=50Hz, LED4=Lockout)",1,1,0x01
```

- **8-Zone (`Z8020C`) `HEX` values:** `1`–`9` = digits `1`–`9`, `0`/`A` = `0` (`0x0A`), `B`–`F` = `*+1`..`*+5` (`11`–`15`), empty/`-`/`_` = erased (`1+3`).
- **16-Zone (`Z16040C`) `HEX` values:** `0`–`9` = digits `0`–`9`, `A`–`F` = `*+0`..`*+5` (`10`–`15`), empty/`-`/`_` = erased (`[Hold-0]`).
- **`LED` values (both panels):** Active LED numbers `1`–`8` (e.g. `1234`, `158`, `126`), empty/`none` for all OFF, or hex mask (`0x23`).
- Minimal 2-column (`address,value`) and 3-column (`address,name,value`) CSVs are also accepted on upload.

---

## Compile & Upload on Debian / Ubuntu Linux

### Using `arduino-cli` (Recommended)

If you have not already installed `arduino-cli` and the ESP8266 core, see [`../mx900-tester/README.md`](../mx900-tester/README.md#compile--upload-on-debian--ubuntu-linux).

1. *(Optional)* Copy `micron-8z-16z-programmer/wifi_secrets.h.example` to `micron-8z-16z-programmer/wifi_secrets.h` (ignored by git) and fill in `WIFI_STA_SSID` / `WIFI_STA_PASS` if you want it to join your home Wi-Fi; otherwise skip this step to use the built-in AP (`Micron-Prog` / `micron1234` at `http://192.168.4.1`).
2. Compile (works on both **1 MB** `d1_mini_lite` and **4 MB** `d1_mini` boards):
   ```bash
   # 1 MB flash (ESP8285 / 1 MB ESP8266EX — safest universal profile)
   arduino-cli compile \
     --fqbn esp8266:esp8266:d1_mini_lite:eesz=1M,xtal=80 \
     micron-8z-16z-programmer

   # Or standard 4 MB Wemos D1 Mini:
   # arduino-cli compile --fqbn esp8266:esp8266:d1_mini micron-8z-16z-programmer
   ```
3. Upload over USB:
   ```bash
   arduino-cli upload \
     -p /dev/ttyUSB0 \
     --fqbn esp8266:esp8266:d1_mini_lite:eesz=1M,xtal=80 \
     micron-8z-16z-programmer
   ```
4. Connect to Wi-Fi **`Micron-Prog`** (password `micron1234`) and open **`http://192.168.4.1`** (or open serial monitor at `115200` baud to see its LAN IP if `WIFI_STA_SSID` was set).

### Using Arduino IDE
1. Add `https://arduino.esp8266.com/stable/package_esp8266com_index.json` under **Preferences → Additional Boards Manager URLs** and install **esp8266 by ESP8266 Community**.
2. Open `micron-8z-16z-programmer/micron-8z-16z-programmer.ino`.
3. Select **Tools → Board → LOLIN(WEMOS) D1 mini (clone)** or **LOLIN(WEMOS) D1 mini Lite** (`80 MHz`, `1M (no SPIFFS)` or `4M`), select your USB port, and click **Upload**.

---

## First-Run Tip
Before running a full write on a live panel:
1. Confirm the top badge shows **`8-Zone Z8020C Ready (24-bit)`** or **`16-Zone Z16040C Ready (40-bit)`** (on 16-zone, verify the DIP 1–4 partition checkboxes match the partitions you want to access).
2. Open **Advanced → Single-Address Probe** and run **Probe Read** on a known location (e.g. `348` or `374` on 8-zone; `400`, `605`, or `661` on 16-zone) to confirm clean Address/Data Mode transitions and LED readback.
3. Click **Read All Settings from Panel → Download CSV** to save a complete backup before writing any changes.
