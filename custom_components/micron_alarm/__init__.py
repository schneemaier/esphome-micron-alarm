"""The Micron Alarm (MX-900) Home Assistant integration."""

from __future__ import annotations

import logging
from pathlib import Path

from homeassistant.components.frontend import add_extra_js_url
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant

from .const import CARD_JS_URL, DOMAIN, FRONTEND_URL_BASE, PLATFORMS, VERSION

try:
    from homeassistant.components.http import StaticPathConfig
except ImportError:  # Home Assistant < 2024.7 fallback
    StaticPathConfig = None  # type: ignore[assignment]

_LOGGER = logging.getLogger(__name__)

_FRONTEND_REGISTERED_KEY = f"{DOMAIN}_frontend_registered"


async def _async_register_frontend(hass: HomeAssistant) -> None:
    """Serve and auto-register the bundled MX-900 Lovelace card JS module."""
    if hass.data.get(_FRONTEND_REGISTERED_KEY):
        return

    frontend_dir = Path(__file__).parent / "frontend"
    if not frontend_dir.is_dir():
        _LOGGER.warning("Micron Alarm frontend directory missing: %s", frontend_dir)
        return

    if StaticPathConfig is not None:
        await hass.http.async_register_static_paths(
            [
                StaticPathConfig(
                    FRONTEND_URL_BASE,
                    str(frontend_dir),
                    cache_headers=False,
                )
            ]
        )
    else:
        hass.http.register_static_path(FRONTEND_URL_BASE, str(frontend_dir), False)

    add_extra_js_url(hass, f"{CARD_JS_URL}?v={VERSION}")
    hass.data[_FRONTEND_REGISTERED_KEY] = True
    _LOGGER.info("Registered Micron MX-900 Lovelace card at %s", CARD_JS_URL)


async def async_setup(hass: HomeAssistant, _config: dict) -> bool:
    """Set up the Micron Alarm component (registers static frontend assets)."""
    await _async_register_frontend(hass)
    return True


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Set up Micron Alarm from a config entry."""
    await _async_register_frontend(hass)
    hass.data.setdefault(DOMAIN, {})[entry.entry_id] = entry
    entry.async_on_unload(entry.add_update_listener(_async_reload_entry))
    await hass.config_entries.async_forward_entry_setups(entry, PLATFORMS)
    return True


async def _async_reload_entry(hass: HomeAssistant, entry: ConfigEntry) -> None:
    """Reload config entry when options are updated."""
    await hass.config_entries.async_reload(entry.entry_id)


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Unload a Micron Alarm config entry."""
    unload_ok = await hass.config_entries.async_unload_platforms(entry, PLATFORMS)
    if unload_ok:
        hass.data.get(DOMAIN, {}).pop(entry.entry_id, None)
    return unload_ok
