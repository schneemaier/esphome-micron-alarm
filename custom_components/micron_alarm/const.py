"""Constants for the Micron Alarm (MX-900) Home Assistant integration."""

from __future__ import annotations

DOMAIN = "micron_alarm"
VERSION = "0.5.0"

PLATFORMS = ["alarm_control_panel"]

# Frontend card hosting
FRONTEND_URL_BASE = "/micron_alarm/frontend"
CARD_JS_FILENAME = "micron-mx900-card.js"
CARD_JS_URL = f"{FRONTEND_URL_BASE}/{CARD_JS_FILENAME}"

# Config & options keys
CONF_DEVICE_ID = "device_id"
CONF_NAME = "name"
CONF_PANEL_TYPE = "panel_type"
CONF_CODE_ARM_REQUIRED = "code_arm_required"
CONF_ARM_AWAY_TEMPLATE = "arm_away_template"
CONF_ARM_NIGHT_TEMPLATE = "arm_night_template"
CONF_DISARM_TEMPLATE = "disarm_template"
CONF_ENTITY_MAP = "entity_map"

# Panel types
PANEL_TYPE_AUTO = "auto"
PANEL_TYPE_8ZONE = "8zone"
PANEL_TYPE_16ZONE = "16zone"
PANEL_TYPES = (PANEL_TYPE_AUTO, PANEL_TYPE_8ZONE, PANEL_TYPE_16ZONE)

# Default command templates sent to the Micron keypad bus
# {code} is replaced with the PIN entered in Home Assistant.
DEFAULT_NAME = "Micron Alarm"
DEFAULT_ARM_AWAY_TEMPLATE = "{code}#"
DEFAULT_ARM_NIGHT_TEMPLATE = "F2"
DEFAULT_DISARM_TEMPLATE = "{code}#"

# Blink detection window for ESPHome's 2 Hz blinking binary sensors (seconds).
# ESPHome toggles blinking sensors every 250 ms (4 transitions/sec);
# observing >= 2 transitions within 1.6 s reliably distinguishes blinking from steady.
BLINK_WINDOW_SECONDS = 1.6
BLINK_MIN_TRANSITIONS = 2

# Service names
SERVICE_SEND_KEYS = "send_keys"
ATTR_KEYS = "keys"

# Logical slots discovered from the ESPHome Micron device
PARTITION_KEYS = ("A", "B", "C", "D")
BEEP_KEYS = ("A", "B", "C", "D")
OUTPUT_KEYS = ("1", "2", "3", "4", "5", "6", "7", "8")
KEYPAD_BUTTON_KEYS = (
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "*",
    "0",
    "#",
    "F1",
    "F2",
    "F3",
)
