"""Native Home Assistant AlarmControlPanel entity for Micron (MX-900) panels."""

from __future__ import annotations

import asyncio
from datetime import timedelta
import logging
import time
from typing import Any

import voluptuous as vol

from homeassistant.components.alarm_control_panel import (
    AlarmControlPanelEntity,
    AlarmControlPanelEntityFeature,
    CodeFormat,
)
from homeassistant.config_entries import ConfigEntry
from homeassistant.const import STATE_ON, STATE_UNAVAILABLE, STATE_UNKNOWN
from homeassistant.core import CALLBACK_TYPE, Event, HomeAssistant, callback
from homeassistant.helpers import entity_platform
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.entity_platform import AddEntitiesCallback
from homeassistant.helpers.event import async_track_state_change_event, async_track_time_interval

from .config_flow import discover_device_entities
from .const import (
    ATTR_KEYS,
    CONF_ARM_AWAY_TEMPLATE,
    CONF_ARM_NIGHT_TEMPLATE,
    CONF_CODE_ARM_REQUIRED,
    CONF_DEVICE_ID,
    CONF_DISARM_TEMPLATE,
    CONF_ENTITY_MAP,
    CONF_NAME,
    CONF_PANEL_TYPE,
    DEFAULT_ARM_AWAY_TEMPLATE,
    DEFAULT_ARM_NIGHT_TEMPLATE,
    DEFAULT_DISARM_TEMPLATE,
    DEFAULT_NAME,
    DOMAIN,
    PANEL_TYPE_AUTO,
    SERVICE_SEND_KEYS,
)
from .entity_discovery import key_token_to_button_slot, parse_key_sequence
from .state_model import (
    ALARM_STATE_ARMED_AWAY,
    ALARM_STATE_ARMED_NIGHT,
    ALARM_STATE_ARMING,
    ALARM_STATE_DISARMED,
    ALARM_STATE_PENDING,
    ALARM_STATE_TRIGGERED,
    MicronDisplayModel,
)

try:
    from homeassistant.components.alarm_control_panel import AlarmControlPanelState

    _STATE_MAP = {
        ALARM_STATE_DISARMED: AlarmControlPanelState.DISARMED,
        ALARM_STATE_ARMING: AlarmControlPanelState.ARMING,
        ALARM_STATE_PENDING: AlarmControlPanelState.PENDING,
        ALARM_STATE_ARMED_AWAY: AlarmControlPanelState.ARMED_AWAY,
        ALARM_STATE_ARMED_NIGHT: AlarmControlPanelState.ARMED_NIGHT,
        ALARM_STATE_TRIGGERED: AlarmControlPanelState.TRIGGERED,
    }
    _USE_ALARM_STATE_ENUM = True
except ImportError:  # Home Assistant < 2024.11 fallback
    _STATE_MAP = {}
    _USE_ALARM_STATE_ENUM = False

_LOGGER = logging.getLogger(__name__)

# Slots tracked as binary_sensor vs text sensor
_TEXT_SLOTS = frozenset({"keypad", "keypadhex", "status"})
_IGNORED_STATE_SLOTS = frozenset(
    {
        "keypad_command",
        "key_0",
        "key_1",
        "key_2",
        "key_3",
        "key_4",
        "key_5",
        "key_6",
        "key_7",
        "key_8",
        "key_9",
        "key_star",
        "key_hash",
        "key_f1",
        "key_f2",
        "key_f3",
    }
)


async def async_setup_entry(
    hass: HomeAssistant,
    entry: ConfigEntry,
    async_add_entities: AddEntitiesCallback,
) -> None:
    """Set up the Micron Alarm control panel from a config entry."""
    device_id = entry.data.get(CONF_DEVICE_ID)
    entity_map = dict(entry.data.get(CONF_ENTITY_MAP, {}))

    # Refresh auto-discovery on startup so newly enabled ESPHome entities appear automatically
    if device_id:
        fresh_map = discover_device_entities(hass, device_id)
        if fresh_map:
            merged = {**entity_map, **fresh_map}
            if merged != entity_map:
                entity_map = merged
                hass.config_entries.async_update_entry(
                    entry, data={**entry.data, CONF_ENTITY_MAP: entity_map}
                )

    entity = MicronAlarmControlPanel(hass, entry, entity_map)
    async_add_entities([entity])

    platform = entity_platform.async_get_current_platform()
    platform.async_register_entity_service(
        SERVICE_SEND_KEYS,
        {vol.Required(ATTR_KEYS): str},
        "async_send_keys",
    )


class MicronAlarmControlPanel(AlarmControlPanelEntity):
    """Home Assistant Alarm Control Panel representing a Micron SCORPION / MX-900 panel."""

    _attr_has_entity_name = False
    _attr_should_poll = False
    _attr_code_format = CodeFormat.NUMBER
    _attr_supported_features = (
        AlarmControlPanelEntityFeature.ARM_AWAY
        | AlarmControlPanelEntityFeature.ARM_NIGHT
    )

    def __init__(
        self,
        hass: HomeAssistant,
        entry: ConfigEntry,
        entity_map: dict[str, str],
    ) -> None:
        self.hass = hass
        self._entry = entry
        self._entity_map = dict(entity_map)
        self._entity_to_slot: dict[str, str] = {
            eid: slot for slot, eid in self._entity_map.items()
        }
        self._attr_name = entry.data.get(CONF_NAME, DEFAULT_NAME)
        self._attr_unique_id = f"{DOMAIN}_{entry.entry_id}"
        self._attr_code_arm_required = entry.options.get(CONF_CODE_ARM_REQUIRED, True)

        self._model = MicronDisplayModel(
            entity_map=self._entity_map,
            configured_panel_type=entry.options.get(CONF_PANEL_TYPE, PANEL_TYPE_AUTO),
        )
        self._unsub_listeners: list[CALLBACK_TYPE] = []
        self._tx_lock = asyncio.Lock()
        self._had_blinks = False

        device_id = entry.data.get(CONF_DEVICE_ID)
        if device_id:
            self._attr_device_info = DeviceInfo(
                identifiers={(DOMAIN, device_id)},
                name=self._attr_name,
                manufacturer="Micron Security",
                model="SCORPION / MX-900 (via ESPHome)",
            )

    @property
    def alarm_state(self) -> Any:
        """Return the modern AlarmControlPanelState enum (HA 2024.11+)."""
        state_str = self._model.compute_alarm_state(time.monotonic())
        if _USE_ALARM_STATE_ENUM:
            return _STATE_MAP[state_str]
        return state_str

    @property
    def state(self) -> str | None:
        """Fallback state string for older Home Assistant versions."""
        if _USE_ALARM_STATE_ENUM:
            return super().state
        return self._model.compute_alarm_state(time.monotonic())

    @property
    def extra_state_attributes(self) -> dict[str, Any]:
        """Expose the complete normalized MX-900 LCD model for dashboards & Lovelace card."""
        return self._model.build_attributes(time.monotonic())

    async def async_added_to_hass(self) -> None:
        """Subscribe to all discovered ESPHome entities and seed initial state."""
        await super().async_added_to_hass()
        now = time.monotonic()

        tracked_entity_ids: list[str] = []
        for slot, entity_id in self._entity_map.items():
            if slot in _IGNORED_STATE_SLOTS:
                continue
            tracked_entity_ids.append(entity_id)
            state_obj = self.hass.states.get(entity_id)
            if state_obj is not None:
                self._ingest_state(slot, state_obj, now, record_transition=False)

        if tracked_entity_ids:
            self._unsub_listeners.append(
                async_track_state_change_event(
                    self.hass,
                    tracked_entity_ids,
                    self._handle_source_state_change,
                )
            )

        # Periodic blink-expiry sweep (only writes state when a blinking indicator settles)
        self._unsub_listeners.append(
            async_track_time_interval(
                self.hass,
                self._handle_blink_sweep,
                timedelta(seconds=1),
            )
        )
        self.async_write_ha_state()

    async def async_will_remove_from_hass(self) -> None:
        """Clean up state change and timer subscriptions."""
        while self._unsub_listeners:
            unsub = self._unsub_listeners.pop()
            unsub()
        await super().async_will_remove_from_hass()

    def _ingest_state(
        self,
        slot: str,
        state_obj: Any,
        now: float,
        record_transition: bool = True,
    ) -> None:
        if state_obj is None or state_obj.state in (STATE_UNAVAILABLE, STATE_UNKNOWN):
            return

        if slot.startswith("zone") and slot[4:].isdigit():
            friendly = state_obj.attributes.get("friendly_name")
            if friendly:
                self._model.set_zone_name(int(slot[4:]), str(friendly))
        elif slot.startswith("output") and slot[6:].isdigit():
            friendly = state_obj.attributes.get("friendly_name")
            if friendly:
                self._model.set_output_name(int(slot[6:]), str(friendly))

        if slot in _TEXT_SLOTS:
            self._model.update_text(slot, str(state_obj.state))
        else:
            self._model.update_binary(
                slot,
                state_obj.state == STATE_ON,
                now=now,
                record_transition=record_transition,
            )

    @callback
    def _handle_source_state_change(self, event: Event) -> None:
        entity_id = event.data.get("entity_id")
        new_state = event.data.get("new_state")
        slot = self._entity_to_slot.get(entity_id or "")
        if not slot or new_state is None:
            return
        now = time.monotonic()
        self._ingest_state(slot, new_state, now, record_transition=True)
        if self._model.has_active_blinks(now):
            self._had_blinks = True
        self.async_write_ha_state()

    @callback
    def _handle_blink_sweep(self, _now: Any) -> None:
        """Refresh state once blinking timers expire so stopped blinks clear promptly."""
        now = time.monotonic()
        blinking = self._model.has_active_blinks(now)
        if blinking or self._had_blinks:
            self._had_blinks = blinking
            self.async_write_ha_state()

    def _render_command(self, template: str, code: str | None) -> str:
        clean_code = (code or "").strip()
        if clean_code.endswith("#") and template.strip().endswith("{code}#") and not template.strip().endswith("##"):
            return template.replace("{code}#", clean_code).strip()
        return template.replace("{code}", clean_code).strip()

    async def async_alarm_disarm(self, code: str | None = None) -> None:
        """Send disarm sequence to the Micron panel."""
        tpl = self._entry.options.get(CONF_DISARM_TEMPLATE, DEFAULT_DISARM_TEMPLATE)
        cmd = self._render_command(tpl, code)
        if cmd:
            await self.async_send_keys(cmd)

    async def async_alarm_arm_away(self, code: str | None = None) -> None:
        """Send Arm Away sequence to the Micron panel."""
        tpl = self._entry.options.get(CONF_ARM_AWAY_TEMPLATE, DEFAULT_ARM_AWAY_TEMPLATE)
        cmd = self._render_command(tpl, code)
        if cmd:
            await self.async_send_keys(cmd)

    async def async_alarm_arm_night(self, code: str | None = None) -> None:
        """Send Arm Night sequence to the Micron panel."""
        tpl = self._entry.options.get(CONF_ARM_NIGHT_TEMPLATE, DEFAULT_ARM_NIGHT_TEMPLATE)
        cmd = self._render_command(tpl, code)
        if cmd:
            await self.async_send_keys(cmd)

    async def async_send_keys(self, keys: str) -> None:
        """Transmit keypad tokens (0-9, *, #, F1, F2, F3) via ESPHome entities."""
        tokens = parse_key_sequence(keys)
        if not tokens:
            _LOGGER.warning("Micron send_keys called with no valid tokens: %r", keys)
            return

        async with self._tx_lock:
            text_entity = self._entity_map.get("keypad_command")
            i = 0
            while i < len(tokens):
                tok = tokens[i]
                # Batch contiguous standard keys (0-9, *, #) through keypad_command when
                # sending multi-key sequences so ESPHome queues them atomically.
                if (
                    text_entity
                    and tok not in ("F1", "F2", "F3")
                    and (len(tokens) > 1 or not self._entity_map.get(key_token_to_button_slot(tok) or ""))
                ):
                    burst: list[str] = []
                    while i < len(tokens) and tokens[i] not in ("F1", "F2", "F3"):
                        burst.append(tokens[i])
                        i += 1
                    payload = "".join(burst)
                    _LOGGER.debug("Sending Micron burst %r via %s", payload, text_entity)
                    await self.hass.services.async_call(
                        "text",
                        "set_value",
                        {"entity_id": text_entity, "value": payload},
                        blocking=True,
                    )
                    if i < len(tokens):
                        await asyncio.sleep(0.25)
                    continue

                # Single key or function key (F1/F2/F3): press its ESPHome button entity
                slot = key_token_to_button_slot(tok)
                btn_entity = self._entity_map.get(slot) if slot else None
                if btn_entity:
                    _LOGGER.debug("Pressing Micron key %s via %s", tok, btn_entity)
                    await self.hass.services.async_call(
                        "button",
                        "press",
                        {"entity_id": btn_entity},
                        blocking=True,
                    )
                elif text_entity and tok not in ("F1", "F2", "F3"):
                    await self.hass.services.async_call(
                        "text",
                        "set_value",
                        {"entity_id": text_entity, "value": tok},
                        blocking=True,
                    )
                else:
                    _LOGGER.warning(
                        "No ESPHome button/text entity mapped for Micron key %s", tok
                    )
                i += 1
                if i < len(tokens):
                    await asyncio.sleep(0.25)
