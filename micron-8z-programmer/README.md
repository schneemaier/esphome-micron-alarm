# Micron 8-Zone (Z8020C) Standalone Settings Programmer

Standalone **Arduino ESP8266** firmware (no ESPHome, no third-party libraries, fits in **1 MB or 4 MB flash**) with an offline Web UI to **read, export to CSV, factory-reset, and write settings** on the **8-zone Micron SCORPION** alarm panel (`Z8020C` / `Z6020C` / `Z4120C`) directly over the 4-wire keypad bus.

## Features

### Panel Utilities (No Programming Mode Required)
Available directly from the Web UI without entering Installer Programming Mode:
- **Alarm Event History (`80#`) & CSV Export:** Reads up to 128 stored alarm events (newest first) by stepping through the panel's recall memory (`80#`, then `#`, exiting with `*`), displays triggered zones live, stops automatically after 3 consecutive empty slots (configurable), and provides a **Download History CSV** (`micron_8zone_history.csv`) button.
- **System Status / Faults Recall (`89#`):** Reads and decodes all 7 Z8020C system fault LEDs (`LED 1` Panic/Fire/Med, `LED 2` Battery, `LED 3` AC Mains, `LED 4` Comms/Dialer, `LED 5` Phone Line, `LED 6` Aux Overload, `LED 7` Siren Fault) and exits cleanly with `*`.
- **Set Panel Clock (`[Hold-6] <Master Code> # <HHMM> #`):** Sets the 24-hour panel clock using your Master User Code, with a one-click **Now** button to fill your browser's current local time.
- **Set / Disable Auto-Arm Time (`[Hold-7] <Master Code> # <HHMM> #`):** Programs daily auto-arming time or disables it (`9999`).
- **Abort Active Dialer / Clear Reporting Queue (`[Hold-0] <Master Code> #`):** Stops an active dialer call attempt and clears queued reports.
- **Quick Standby Controls:** Arm/Disarm (`<User Code> #`), Smoke Detector Reset (`7#`), Toggle Chime Area A/B (`71#` / `72#`), Quick Arm Area A/B (`1#` / `2#`), Instant Night Arm Area A/B (`81#` / `82#`), Delayed Night Arm Area A/B (`91#` / `92#`), and Force Modem Answer (`99#`). *(Panic/Fire/Medical triggers are intentionally omitted for safety.)*

### Installer Programming Mode (Settings Backup, Defaults & CSV)
- **Administrator Password Required:** Every Read, Write, Default Reset, and Probe action requires the 4-digit Installer / Programming Code (`Programozói kód`, Location `160`, factory default `0000`) entered in the Web UI, and verifies that the panel actually enters Programming Address Mode (`S1` solid) before touching any location.
- **Read All 178 Settings & Export CSV:** Reads all programmable Z8020C locations (`0`–`482`, skipping reserved/spare slots), streams each decoded setting and raw LED bitmask live to the Web UI table as it is read, and unlocks a **Download CSV** button (`micron_8zone_settings.csv`).
- **Write Built-in Factory Defaults:** Resets every Z8020C setting to the manual's factory defaults using read-before-write diffing (only modifies locations that differ) and optional readback verification.
- **Write Defaults / Settings from User CSV:** Upload a previously exported or hand-edited CSV file via the Web UI (drag-and-drop or file picker), inspect live diffs against current panel values, and choose either:
  - **Write Defaults Based on CSV (All 178):** writes the CSV values and resets any omitted locations to built-in factory defaults.
  - **Write Only CSV Rows:** updates only the addresses listed in the uploaded CSV.
- **Safety Protections:**
  - **Preserve Installer Code (`Loc 160`)** enabled by default during writes/resets so you don't accidentally overwrite your admin code.
  - **Disable Phone Dialer (`Loc 361`)** enabled by default on factory defaults / omitted CSV rows — erases Call Attempts (`Loc 361`, manual default `8`) so the dialer relay does not click repeatedly after an alarm or disarm when no phone line is connected.
  - **Emergency Programming Lockout Guard (`Loc 410` LED 3)** prevents clearing the `1+3` power-up recovery flag unless explicitly enabled in Advanced settings.
  - **STOP / Exit** button aborts any active job and exits recall (`*`) or programming mode (`* * *`) cleanly back to standby.
- **Diagnostics & Calibration:** Live Zone 1–8 / S1 / AC / S2 / BAT LED monitor, **Single-Address Probe Read/Write**, live physical keypad sniffer, adjustable hold-down duration (`Hold frames`, default `85` ≈ 2.7 s), and editable hex scan codes for two-key combos (`1+3` Erase and `*+1`..`*+5` Hex `B`–`F`).

---

## Hardware Wiring

Uses the **exact same Wemos D1 Mini interface circuit** as the main ESPHome schematic ([`../Schematic.png`](../Schematic.png)):

| Wemos D1 Mini Pin | Signal | Polarity | Notes |
|---|---|---|---|
| `D1` (`GPIO5`) | `CLOCK` | `inverted: true` | Single `CHANGE` (`ANY_EDGE`) interrupt pin (via voltage divider) |
| `D2` (`GPIO4`) | `DATA_IN` | `inverted: true` | Bus data read (via voltage divider) |
| `D5` (`GPIO14`) | `DATA_OUT` | non-inverted | Open-collector NPN driver pulling `DATA` low |
| `GND` | `GND` | — | Common ground with alarm panel |

> **Important:** Ensure the alarm panel is **disarmed** before starting any read or write operation, and keep any connected keypads untouched while a job is running.
>
> **Siren Output Caution (`Loc 426` LED 4):** Check Location `426` LED 4 before writing factory defaults if your panel drives **8 Ω horn speakers** vs. a **12 V self-driven siren**. The Hungarian manual defaults `Loc 426` to all OFF (`12 V` siren); the English v1.2 manual defaults LED 4 ON (horn speaker wail). Read & export your current settings first so you have a full backup!

---

## CSV File Format

Exported and downloadable template CSVs use 7 columns:

```csv
address,type,length,name,value,default_value,raw_leds
0,HEX,64,"Phone Number List & Formats",,,-
64,HEX,4,"User 1 Code",1234,1234,0x01;0x02;0x03;0x04
160,HEX,4,"Installer Code",0000,0000,0x0a;0x0a;0x0a;0x0a
348,HEX,1,"Area A Exit Delay (x10s)",6,6,0x06
360,HEX,1,"Rings Before Answer (1-15)",F,F,0x0f
374,LED,1,"Area A Zones",12345678,12345678,0xff
410,LED,1,"Misc System Settings",235,235,0x16
```

- **`HEX` values (`0`–`373`):**
  - `1`–`9` = digits `1`–`9`
  - `0` (or `A`) = digit `0` (stored as `10` / `0x0A` on Z8020C)
  - `B`, `C`, `D`, `E`, `F` = `*+1` (`11`), `*+2` (`12`), `*+3` (`13`), `*+4` (`14`), `*+5` (`15`)
  - Empty (or `-` / `_`) = Erased (`1+3`)
  - For 1-digit fields (`316`–`373`), decimal `10`–`15` is also accepted on upload and converted automatically to `0`/`B`–`F`.
- **`LED` values (`374`–`482`):**
  - List of active LED numbers `1`–`8`, e.g., `12345678`, `235`, `246`, or empty/`none` for all OFF. Hex masks (`0x16`) are also accepted on upload.
- Minimal 2-column (`address,value`) and 3-column (`address,name,value`) CSVs are also accepted on upload.

---

## Compile & Upload on Debian / Ubuntu Linux

### Using `arduino-cli` (Recommended)

If you have not already installed `arduino-cli` and the ESP8266 core, see [`../mx900-tester/README.md`](../mx900-tester/README.md#compile--upload-on-debian--ubuntu-linux).

1. *(Optional)* Copy `micron-8z-programmer/wifi_secrets.h.example` to `micron-8z-programmer/wifi_secrets.h` (ignored by git) and fill in `WIFI_STA_SSID` / `WIFI_STA_PASS` if you want it to join your home Wi-Fi; otherwise skip this step to use the built-in AP (`Micron-8Z-Prog` / `micron1234` at `http://192.168.4.1`).
2. Compile (works on both **1 MB** `d1_mini_lite` and **4 MB** `d1_mini` boards):
   ```bash
   # 1 MB flash (ESP8285 / 1 MB ESP8266EX — safest universal profile)
   arduino-cli compile \
     --fqbn esp8266:esp8266:d1_mini_lite:eesz=1M,xtal=80 \
     micron-8z-programmer

   # Or standard 4 MB Wemos D1 Mini:
   # arduino-cli compile --fqbn esp8266:esp8266:d1_mini micron-8z-programmer
   ```
3. Upload over USB:
   ```bash
   arduino-cli upload \
     -p /dev/ttyUSB0 \
     --fqbn esp8266:esp8266:d1_mini_lite:eesz=1M,xtal=80 \
     micron-8z-programmer
   ```
4. Connect to Wi-Fi **`Micron-8Z-Prog`** (password `micron1234`) and open **`http://192.168.4.1`** (or open serial monitor at `115200` baud to see its LAN IP if `WIFI_STA_SSID` was set).

### Using Arduino IDE
1. Add `https://arduino.esp8266.com/stable/package_esp8266com_index.json` under **Preferences → Additional Boards Manager URLs** and install **esp8266 by ESP8266 Community**.
2. Open `micron-8z-programmer/micron-8z-programmer.ino`.
3. Select **Tools → Board → LOLIN(WEMOS) D1 mini (clone)** or **LOLIN(WEMOS) D1 mini Lite** (`80 MHz`, `1M (no SPIFFS)` or `4M`), select your USB port, and click **Upload**.

---

## First-Run Tip
Before running a full write on a live panel:
1. Enter your 4-digit **Administrator Password** and click **Read All Settings from Panel** → **Download CSV** to save a complete backup.
2. Open **Advanced → Single-Address Probe** and verify one known location (e.g., `348` Area A Exit Delay or `374` Area A Zones).
3. If your CSV uses hex digits `B`–`F` or erasing (`1+3`), press `1+3` (while disarmed/in programming mode) on a physical keypad and confirm **Sniffed Key** matches the default `0x58` in the calibration box (adjust if your keypad reports a different code).
