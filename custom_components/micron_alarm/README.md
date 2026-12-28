# Micron Alarm (MX-900) — Home Assistant Integration & Lovelace Card

Custom Home Assistant integration for **Micron SCORPION** alarm panels (`8-zone Z8020C` and `16-zone Z16040C`) connected via the [ESPHome Micron component](../../README.md).

## Features

- **UI Config Flow & Auto-Discovery** — Select your ESPHome Micron device in **Settings → Devices & Services → Add Integration → Micron Alarm (MX-900)**. All zones (`1–8` or `1–16`), partitions (`A–D`), AC mains / battery, alarm, fault, night, siren, beepers, keypad history, and button/text controls are mapped automatically.
- **Native `alarm_control_panel` Entity** — Exposes `disarmed`, `arming`, `armed_away`, `armed_night`, `pending`, and `triggered` states, tracks 2 Hz blinking indicators (`off` / `on` / `blinking`), and supports arming/disarming with configurable key templates (`{code}#`, `F1`, `F2`, `F3`, etc.).
- **Bundled Interactive MX-900 Lovelace Card (`custom:micron-mx900-card`)** — Automatically served and registered by the integration (no manual Lovelace resource entry needed):
  - Authentic SVG Micron MX-900 faceplate with translucent silver upper hood, `micron` wordmark, backlit cyan/teal LCD, and backlit lime-green oval keys (`1–9`, `*`, `0`, `#`, `F1–F3`).
  - Unified **MX-900 2×8 LCD screen** (`1–8` / `9–16` + `2×2` `A/B/C/D` grid) shared across both 8-zone and 16-zone panels (unused zones `9–16` and partitions `C/D` remain off on 8-zone panels), with subtle ghost segments and live blinking animation.
  - Verified status icons: AC Plug (blinks on battery), Fault `!`, stationary Alarm Bell with alternating left/right clapper tongue, Night Moon, Open/Closed/Arming/Alarm Padlock, and `2×2` Partition Grid.
  - Visual Lovelace Card Editor with theme switcher (`Classic Cyan` / `Soft Teal`), `Direct` vs `Buffered` PIN entry mode, recent keypad history bar, and optional piezo click sound.
- **Service `micron_alarm.send_keys`** — Transmit any key or sequence (`"1234#"`, `"F1"`, `"F2"`, `"F3"`, `"*"`, `"#"`) from automations or scripts.

---

## Installation

### Option 1: Home Assistant Marketplace (Recommended — HA 2026.11+)

1. Open **Settings → Marketplace** (accept the first-run community notice if prompted).
2. Click **Add from link** in the upper-right corner (link your GitHub account via device sign-in if prompted).
3. Enter `https://github.com/schneemaier/esphome-micron-alarm` (if asked for **Type**, select **Integration**) and click **Add**.
4. Open **Micron Alarm (MX-900)** and click **Install**.
5. Reload your browser (or restart Home Assistant if prompted).

*(On older Home Assistant versions `< 2026.11`, add the same URL as a custom **Integration** repository in HACS.)*

### Option 2: Manual Installation

1. Copy `custom_components/micron_alarm/` into your Home Assistant `/config/custom_components/micron_alarm/` directory.
2. Restart Home Assistant.

---

## Setup

1. Ensure your ESP8266 running the [ESPHome Micron component](../../example-config.yaml) is already added to Home Assistant via the ESPHome integration.
2. Go to **Settings → Devices & Services → Add Integration** and search for **Micron Alarm (MX-900)**.
3. Pick your ESPHome Micron device, choose Panel Type (`Auto-detect`, `8-Zone`, or `16-Zone`), and submit.
4. Click **Configure** on the integration entry at any time to customize Arm Away / Arm Night / Disarm command templates (`{code}#`, `*{code}#`, `{code}##`, `F1`, `#`, etc.), toggle **Require code to arm**, or re-scan entities after updating your ESPHome YAML.

> **Using Home Assistant's built-in Alarm card:** Home Assistant's default numeric popup only shows digits `0–9` and `✓` (no `*` or `#`). You do **not** need to type `#` there — enter your digits only and press **`✓`**, which automatically sends your configured command template (default `{code}#`). For a full keypad with `*`, `#`, `F1–F3`, and the live MX-900 LCD, add the bundled **`Micron MX-900 Alarm Keypad`** card below.

---

## Adding the MX-900 Keypad Card to a Dashboard

Because the integration automatically registers `/micron_alarm/frontend/micron-mx900-card.js`, you can add the full MX-900 keypad card (with `1–9`, `*`, `0`, `#`, `F1–F3` and live LCD) straight from the Dashboard UI:

1. Edit any Lovelace dashboard → **Add Card** → search for **Micron MX-900 Alarm Keypad** (hard-refresh your browser once after installing).
2. Or add via YAML:

```yaml
type: custom:micron-mx900-card
entity: alarm_control_panel.micron_alarm
```

### Full Card Options

```yaml
type: custom:micron-mx900-card
entity: alarm_control_panel.micron_alarm
panel_type: auto            # auto | 8zone | 16zone
theme: classic_cyan         # classic_cyan | teal_soft
input_mode: direct          # direct (instant tap) | buffered (send on # / Send)
show_status_bar: true
show_keypad_history: true
key_sound: false            # optional Web Audio piezo click / beep
max_width: 340
```

### Sending Keys in Automations

```yaml
action: micron_alarm.send_keys
target:
  entity_id: alarm_control_panel.micron_alarm
data:
  keys: "1234#"
```
