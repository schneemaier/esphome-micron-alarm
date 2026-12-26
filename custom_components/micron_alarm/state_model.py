"""Pure state & blink tracker for translating Micron ESPHome entities into MX-900 state."""

from __future__ import annotations

from collections import deque
from dataclasses import dataclass, field
from typing import Any

from .const import (
    BEEP_KEYS,
    BLINK_MIN_TRANSITIONS,
    BLINK_WINDOW_SECONDS,
    PANEL_TYPE_8ZONE,
    PANEL_TYPE_16ZONE,
    PANEL_TYPE_AUTO,
    PARTITION_KEYS,
)
from .entity_discovery import infer_panel_type

STATE_OFF = "off"
STATE_ON = "on"
STATE_BLINKING = "blinking"

ALARM_STATE_DISARMED = "disarmed"
ALARM_STATE_ARMED_AWAY = "armed_away"
ALARM_STATE_ARMED_NIGHT = "armed_night"
ALARM_STATE_TRIGGERED = "triggered"


@dataclass
class _SlotHistory:
    """Tracks recent ON/OFF toggle timestamps for a single binary_sensor slot."""

    current: bool = False
    transitions: deque[float] = field(default_factory=lambda: deque(maxlen=12))


class MicronDisplayModel:
    """Tracks Micron binary/text sensor updates and synthesizes MX-900 LCD + alarm state."""

    def __init__(
        self,
        entity_map: dict[str, str],
        configured_panel_type: str = PANEL_TYPE_AUTO,
        blink_window_s: float = BLINK_WINDOW_SECONDS,
    ) -> None:
        self._entity_map = dict(entity_map)
        self._configured_panel_type = configured_panel_type
        self._blink_window_s = blink_window_s
        self._binary: dict[str, _SlotHistory] = {}
        self._text: dict[str, str] = {}
        self._zone_names: dict[int, str] = {}

    def update_entity_map(self, entity_map: dict[str, str], panel_type: str | None = None) -> None:
        self._entity_map = dict(entity_map)
        if panel_type is not None:
            self._configured_panel_type = panel_type

    def set_zone_name(self, zone_num: int, friendly_name: str) -> None:
        if 1 <= zone_num <= 16 and friendly_name:
            self._zone_names[zone_num] = friendly_name

    def update_binary(self, slot: str, is_on: bool, now: float, record_transition: bool = True) -> None:
        hist = self._binary.get(slot)
        if hist is None:
            hist = _SlotHistory(current=is_on)
            self._binary[slot] = hist
            return
        if hist.current != is_on:
            hist.current = is_on
            if record_transition:
                hist.transitions.append(now)

    def update_text(self, slot: str, value: str) -> None:
        self._text[slot] = value

    def _prune(self, hist: _SlotHistory, now: float) -> None:
        cutoff = now - self._blink_window_s
        while hist.transitions and hist.transitions[0] < cutoff:
            hist.transitions.popleft()

    def slot_mode(self, slot: str, now: float) -> str:
        """Return 'off', 'on', or 'blinking' for a tracked binary slot."""
        hist = self._binary.get(slot)
        if hist is None:
            return STATE_OFF
        self._prune(hist, now)
        if len(hist.transitions) >= BLINK_MIN_TRANSITIONS:
            return STATE_BLINKING
        return STATE_ON if hist.current else STATE_OFF

    def slot_is_active(self, slot: str, now: float) -> bool:
        """Return True when a slot is either steadily ON or actively blinking."""
        return self.slot_mode(slot, now) != STATE_OFF

    def has_active_blinks(self, now: float) -> bool:
        """Return True if any slot currently has unpruned blink transitions."""
        for hist in self._binary.values():
            self._prune(hist, now)
            if len(hist.transitions) >= BLINK_MIN_TRANSITIONS:
                return True
        return False

    def resolved_panel_type(self) -> str:
        if self._configured_panel_type in (PANEL_TYPE_8ZONE, PANEL_TYPE_16ZONE):
            return self._configured_panel_type
        return infer_panel_type(self._entity_map, self._text.get("status"))

    def compute_alarm_state(self, now: float) -> str:
        """Compute Home Assistant AlarmControlPanel state string."""
        if self.slot_is_active("alarm", now) or self.slot_is_active("siren", now):
            return ALARM_STATE_TRIGGERED

        if self.slot_is_active("night", now):
            return ALARM_STATE_ARMED_NIGHT

        # Armed if any partition indicator A..D is ON or blinking
        for part in PARTITION_KEYS:
            if self.slot_is_active(f"zone{part}", now):
                return ALARM_STATE_ARMED_AWAY

        return ALARM_STATE_DISARMED

    def build_attributes(self, now: float) -> dict[str, Any]:
        """Build the structured MX-900 LCD & diagnostic attribute dictionary."""
        panel_type = self.resolved_panel_type()
        zones_count = 16 if panel_type == PANEL_TYPE_16ZONE else 8

        connected_hist = self._binary.get("connected")
        connected = connected_hist.current if connected_hist is not None else True

        zones: dict[str, str] = {}
        active_zones: list[int] = []
        for idx in range(1, zones_count + 1):
            mode = self.slot_mode(f"zone{idx}", now)
            zones[str(idx)] = mode
            if mode != STATE_OFF:
                active_zones.append(idx)

        partitions: dict[str, str] = {}
        armed_partitions: list[str] = []
        active_parts = PARTITION_KEYS if panel_type == PANEL_TYPE_16ZONE else ("A", "B")
        for part in active_parts:
            mode = self.slot_mode(f"zone{part}", now)
            partitions[part] = mode
            if mode != STATE_OFF:
                armed_partitions.append(part)

        m_mode = self.slot_mode("m", now)
        battery_on = self.slot_is_active("battery", now)
        # On real MX-900 hardware, AC failure / running on battery makes the plug icon blink
        if battery_on:
            power_icon = STATE_BLINKING
        else:
            power_icon = m_mode

        alarm_on = self.slot_is_active("alarm", now) or self.slot_is_active("siren", now)
        fault_mode = self.slot_mode("fault", now)
        night_mode = self.slot_mode("night", now)
        siren_on = self.slot_is_active("siren", now)

        # Padlock state matches verified MX-900 behavior:
        #   - alarm active: animates open/closed
        #   - any partition armed or night armed: closed
        #   - disarmed: open
        if alarm_on:
            lock_state = "alarm"
        elif armed_partitions or night_mode != STATE_OFF:
            lock_state = "closed"
        else:
            lock_state = "open"

        beeps: dict[str, bool] = {}
        for part in active_parts:
            beeps[part] = self.slot_is_active(f"beep{part}", now)

        return {
            "panel_type": panel_type,
            "zones_count": zones_count,
            "connected": connected,
            "zones": zones,
            "active_zones": active_zones,
            "zone_names": {str(k): v for k, v in self._zone_names.items() if k <= zones_count},
            "partitions": partitions,
            "armed_partitions": armed_partitions,
            "ac_mains": power_icon,
            "battery": battery_on,
            "fault": fault_mode,
            "alarm": alarm_on,
            "night": night_mode,
            "siren": siren_on,
            "lock": lock_state,
            "beeps": beeps,
            "beep_active": any(beeps.values()),
            "keypad_history": self._text.get("keypad", ""),
            "keypad_hex": self._text.get("keypadhex", ""),
            "raw_status": self._text.get("status", ""),
            "entity_map": dict(self._entity_map),
        }
