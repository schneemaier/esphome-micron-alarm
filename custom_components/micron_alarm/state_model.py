"""Pure state & blink tracker for translating Micron ESPHome entities into MX-900 state."""

from __future__ import annotations

from collections import deque
from dataclasses import dataclass, field
from typing import Any

from .const import (
    BEEP_KEYS,
    BLINK_MIN_TRANSITIONS,
    BLINK_WINDOW_SECONDS,
    OUTPUT_KEYS,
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
ALARM_STATE_ARMING = "arming"
ALARM_STATE_PENDING = "pending"
ALARM_STATE_ARMED_AWAY = "armed_away"
ALARM_STATE_ARMED_NIGHT = "armed_night"
ALARM_STATE_TRIGGERED = "triggered"

RHYTHMIC_BEEP_GAP_SECONDS = 2.6
ARMING_ENTER_WINDOW_SECONDS = 4.0
_BEEP_SLOTS = frozenset(f"beep{k}" for k in BEEP_KEYS)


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
        self._output_names: dict[int, str] = {}
        self._beep_rise_times: deque[float] = deque(maxlen=12)
        self._last_beep_active: float | None = None
        self._prev_armed_parts: set[str] = set()
        self._armed_since: float | None = None
        self._arming_latched: bool = False

    def update_entity_map(self, entity_map: dict[str, str], panel_type: str | None = None) -> None:
        self._entity_map = dict(entity_map)
        if panel_type is not None:
            self._configured_panel_type = panel_type

    def set_zone_name(self, zone_num: int, friendly_name: str) -> None:
        if 1 <= zone_num <= 16 and friendly_name:
            self._zone_names[zone_num] = friendly_name

    def set_output_name(self, output_num: int, friendly_name: str) -> None:
        if 1 <= output_num <= 8 and friendly_name:
            self._output_names[output_num] = friendly_name

    def update_binary(self, slot: str, is_on: bool, now: float, record_transition: bool = True) -> None:
        hist = self._binary.get(slot)
        if hist is None:
            hist = _SlotHistory(current=is_on)
            self._binary[slot] = hist
            if is_on and slot in _BEEP_SLOTS:
                self._beep_rise_times.append(now)
                self._last_beep_active = now
            return
        if hist.current != is_on:
            hist.current = is_on
            if record_transition:
                hist.transitions.append(now)
                if is_on and slot in _BEEP_SLOTS:
                    self._beep_rise_times.append(now)
                    self._last_beep_active = now
        elif is_on and slot in _BEEP_SLOTS:
            self._last_beep_active = now

    def update_text(self, slot: str, value: str) -> None:
        self._text[slot] = value

    def _prune(self, hist: _SlotHistory, now: float) -> None:
        cutoff = now - self._blink_window_s
        while hist.transitions and hist.transitions[0] < cutoff:
            hist.transitions.popleft()

    def _beep_status(self, now: float) -> tuple[bool, bool, bool]:
        """Return (any_beep_on_now, beep_recent, rhythmic_beep_active)."""
        any_now = any(
            (h := self._binary.get(slot)) is not None and h.current
            for slot in _BEEP_SLOTS
        )
        if any_now:
            self._last_beep_active = now
        cutoff = now - RHYTHMIC_BEEP_GAP_SECONDS
        while self._beep_rise_times and self._beep_rise_times[0] < cutoff:
            self._beep_rise_times.popleft()
        beep_recent = self._last_beep_active is not None and (now - self._last_beep_active) <= RHYTHMIC_BEEP_GAP_SECONDS
        any_beep_blinking = any(self.slot_mode(slot, now) == STATE_BLINKING for slot in _BEEP_SLOTS)
        rhythmic = beep_recent and (len(self._beep_rise_times) >= 2 or any_beep_blinking)
        return any_now, beep_recent, rhythmic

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
        """Return True if any slot has unpruned blink transitions or active interim timers."""
        if self._arming_latched:
            return True
        if self._last_beep_active is not None and (now - self._last_beep_active) <= RHYTHMIC_BEEP_GAP_SECONDS:
            return True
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
            self._arming_latched = False
            self._prev_armed_parts.clear()
            return ALARM_STATE_TRIGGERED

        panel_type = self.resolved_panel_type()
        active_parts = PARTITION_KEYS if panel_type == PANEL_TYPE_16ZONE else ("A", "B")
        part_modes = {p: self.slot_mode(f"zone{p}", now) for p in active_parts}
        armed_parts = {p for p, m in part_modes.items() if m != STATE_OFF}
        blinking_parts = {p for p, m in part_modes.items() if m == STATE_BLINKING}
        night_active = self.slot_is_active("night", now)

        if not armed_parts and not night_active:
            self._arming_latched = False
            self._prev_armed_parts.clear()
            return ALARM_STATE_DISARMED

        if armed_parts - self._prev_armed_parts:
            self._armed_since = now
        self._prev_armed_parts = armed_parts

        any_beep_now, beep_recent, rhythmic_beep = self._beep_status(now)
        zones_count = 16 if panel_type == PANEL_TYPE_16ZONE else 8
        any_zone_on = any(self.slot_is_active(f"zone{idx}", now) for idx in range(1, zones_count + 1))
        just_armed = self._armed_since is not None and (now - self._armed_since) <= ARMING_ENTER_WINDOW_SECONDS

        if panel_type == PANEL_TYPE_16ZONE:
            if blinking_parts or (just_armed and any_zone_on and beep_recent):
                self._arming_latched = True
                return ALARM_STATE_ARMING
            self._arming_latched = False
            if rhythmic_beep:
                return ALARM_STATE_PENDING
        else:
            # 8-zone: partitions A/B stay solid ON while zones are ON and panel emits rhythmic exit beeps
            if self._arming_latched and beep_recent:
                return ALARM_STATE_ARMING
            if just_armed and any_zone_on and (any_beep_now or beep_recent):
                self._arming_latched = True
                return ALARM_STATE_ARMING
            self._arming_latched = False
            if rhythmic_beep:
                return ALARM_STATE_PENDING

        if night_active:
            return ALARM_STATE_ARMED_NIGHT

        return ALARM_STATE_ARMED_AWAY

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

        exp_hist = self._binary.get("expander_connected")
        expander_connected: bool | None = exp_hist.current if exp_hist is not None else None

        outputs: dict[str, bool] = {}
        active_outputs: list[int] = []
        if expander_connected is not False:
            for key in OUTPUT_KEYS:
                slot = f"output{key}"
                if slot in self._entity_map or slot in self._binary:
                    is_on = self.slot_is_active(slot, now)
                    outputs[key] = is_on
                    if is_on:
                        active_outputs.append(int(key))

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
            "expander_connected": expander_connected,
            "outputs": outputs,
            "active_outputs": active_outputs,
            "output_names": {str(k): v for k, v in self._output_names.items() if str(k) in outputs},
            "keypad_history": self._text.get("keypad", ""),
            "keypad_hex": self._text.get("keypadhex", ""),
            "raw_status": self._text.get("status", ""),
            "entity_map": dict(self._entity_map),
        }
