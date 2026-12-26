"""Config flow and options flow for the Micron Alarm (MX-900) integration."""

from __future__ import annotations

from typing import Any

import voluptuous as vol

from homeassistant import config_entries
from homeassistant.core import HomeAssistant, callback
from homeassistant.helpers import device_registry as dr, entity_registry as er, selector

from .const import (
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
    PANEL_TYPES,
)
from .entity_discovery import EntityDescriptor, discover_micron_entities


def discover_device_entities(hass: HomeAssistant, device_id: str) -> dict[str, str]:
    """Read Home Assistant's entity registry for a device and map Micron slots."""
    ent_reg = er.async_get(hass)
    entries = er.async_entries_for_device(ent_reg, device_id, include_disabled_entities=False)
    descriptors = [
        EntityDescriptor(
            entity_id=entry.entity_id,
            domain=entry.domain,
            original_name=entry.original_name,
            name=entry.name,
            unique_id=entry.unique_id,
        )
        for entry in entries
    ]
    return discover_micron_entities(descriptors)


class MicronAlarmConfigFlow(config_entries.ConfigFlow, domain=DOMAIN):
    """Handle a config flow for Micron Alarm (MX-900)."""

    VERSION = 1

    async def async_step_user(
        self, user_input: dict[str, Any] | None = None
    ) -> config_entries.FlowResult:
        """Select the ESPHome Micron device and configure basic options."""
        errors: dict[str, str] = {}

        if user_input is not None:
            device_id = user_input[CONF_DEVICE_ID]
            await self.async_set_unique_id(device_id)
            self._abort_if_unique_id_configured()

            entity_map = discover_device_entities(self.hass, device_id)
            if not entity_map:
                errors["base"] = "no_entities_found"
            else:
                dev_reg = dr.async_get(self.hass)
                device = dev_reg.async_get(device_id)
                title = (
                    user_input.get(CONF_NAME)
                    or (device.name_by_user or device.name if device else None)
                    or DEFAULT_NAME
                )
                return self.async_create_entry(
                    title=title,
                    data={
                        CONF_DEVICE_ID: device_id,
                        CONF_NAME: title,
                        CONF_ENTITY_MAP: entity_map,
                    },
                    options={
                        CONF_PANEL_TYPE: user_input.get(CONF_PANEL_TYPE, PANEL_TYPE_AUTO),
                        CONF_CODE_ARM_REQUIRED: user_input.get(CONF_CODE_ARM_REQUIRED, True),
                        CONF_ARM_AWAY_TEMPLATE: DEFAULT_ARM_AWAY_TEMPLATE,
                        CONF_ARM_NIGHT_TEMPLATE: DEFAULT_ARM_NIGHT_TEMPLATE,
                        CONF_DISARM_TEMPLATE: DEFAULT_DISARM_TEMPLATE,
                    },
                )

        schema = vol.Schema(
            {
                vol.Required(CONF_DEVICE_ID): selector.DeviceSelector(
                    selector.DeviceSelectorConfig(integration="esphome")
                ),
                vol.Optional(CONF_NAME, default=DEFAULT_NAME): str,
                vol.Optional(CONF_PANEL_TYPE, default=PANEL_TYPE_AUTO): selector.SelectSelector(
                    selector.SelectSelectorConfig(
                        options=list(PANEL_TYPES),
                        translation_key="panel_type",
                        mode=selector.SelectSelectorMode.DROPDOWN,
                    )
                ),
                vol.Optional(CONF_CODE_ARM_REQUIRED, default=True): bool,
            }
        )

        return self.async_show_form(step_id="user", data_schema=schema, errors=errors)

    @staticmethod
    @callback
    def async_get_options_flow(
        config_entry: config_entries.ConfigEntry,
    ) -> MicronAlarmOptionsFlow:
        """Return the options flow handler."""
        return MicronAlarmOptionsFlow(config_entry)


class MicronAlarmOptionsFlow(config_entries.OptionsFlow):
    """Handle options for an existing Micron Alarm config entry."""

    def __init__(self, config_entry: config_entries.ConfigEntry) -> None:
        self._config_entry = config_entry

    async def async_step_init(
        self, user_input: dict[str, Any] | None = None
    ) -> config_entries.FlowResult:
        """Manage panel type, command templates, and entity re-scanning."""
        if user_input is not None:
            rescan = user_input.pop("rescan_entities", False)
            if rescan:
                device_id = self._config_entry.data.get(CONF_DEVICE_ID)
                if device_id:
                    new_map = discover_device_entities(self.hass, device_id)
                    if new_map:
                        new_data = {**self._config_entry.data, CONF_ENTITY_MAP: new_map}
                        self.hass.config_entries.async_update_entry(
                            self._config_entry, data=new_data
                        )
            return self.async_create_entry(title="", data=user_input)

        opts = self._config_entry.options
        schema = vol.Schema(
            {
                vol.Optional(
                    CONF_PANEL_TYPE,
                    default=opts.get(CONF_PANEL_TYPE, PANEL_TYPE_AUTO),
                ): selector.SelectSelector(
                    selector.SelectSelectorConfig(
                        options=list(PANEL_TYPES),
                        translation_key="panel_type",
                        mode=selector.SelectSelectorMode.DROPDOWN,
                    )
                ),
                vol.Optional(
                    CONF_CODE_ARM_REQUIRED,
                    default=opts.get(CONF_CODE_ARM_REQUIRED, True),
                ): bool,
                vol.Optional(
                    CONF_ARM_AWAY_TEMPLATE,
                    default=opts.get(CONF_ARM_AWAY_TEMPLATE, DEFAULT_ARM_AWAY_TEMPLATE),
                ): str,
                vol.Optional(
                    CONF_ARM_NIGHT_TEMPLATE,
                    default=opts.get(CONF_ARM_NIGHT_TEMPLATE, DEFAULT_ARM_NIGHT_TEMPLATE),
                ): str,
                vol.Optional(
                    CONF_DISARM_TEMPLATE,
                    default=opts.get(CONF_DISARM_TEMPLATE, DEFAULT_DISARM_TEMPLATE),
                ): str,
                vol.Optional("rescan_entities", default=False): bool,
            }
        )

        return self.async_show_form(step_id="init", data_schema=schema)
