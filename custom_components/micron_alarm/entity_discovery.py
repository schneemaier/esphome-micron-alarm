"""Auto-discovery helpers mapping ESPHome Micron entities to logical MX-900 slots."""

from __future__ import annotations

from dataclasses import dataclass
import re
from typing import Iterable

from .const import PANEL_TYPE_8ZONE, PANEL_TYPE_16ZONE


@dataclass(frozen=True)
class EntityDescriptor:
    """Minimal Home Assistant entity registry metadata used for discovery."""

    entity_id: str
    domain: str
    original_name: str | None = None
    name: str | None = None
    unique_id: str | None = None


def _norm(value: str | None) -> str:
    if not value:
        return ""
    return re.sub(r"[^a-z0-9*#]+", " ", value.lower()).strip()


def _object_id(entity_id: str) -> str:
    return entity_id.split(".", 1)[1].lower() if "." in entity_id else entity_id.lower()


def _text_haystack(desc: EntityDescriptor) -> tuple[str, str, str]:
    """Return normalized (display_name, object_id, unique_id)."""
    display = _norm(desc.name or desc.original_name)
    obj = _norm(_object_id(desc.entity_id).replace("_", " "))
    uid = _norm(desc.unique_id)
    return display, obj, uid


def _match_button_key(desc: EntityDescriptor) -> str | None:
    """Match an ESPHome button entity to a logical keypad key slot."""
    raw_names = [desc.name or "", desc.original_name or ""]
    for raw in raw_names:
        stripped = raw.strip()
        lowered = stripped.lower()
        # Exact punctuation matches before normalization strips * or #
        if lowered in ("key *", "*", "star", "key star"):
            return "key_star"
        if lowered in ("key #", "#", "hash", "pound", "key hash"):
            return "key_hash"
        m = re.fullmatch(r"(?:.*?\b)?key\s*([0-9]|f[1-3])", lowered)
        if m:
            tok = m.group(1)
            return f"key_{tok}"

    display, obj, uid = _text_haystack(desc)
    for text in (display, obj, uid):
        if not text:
            continue
        if re.search(r"\bkey\s*(?:star|\*)\b", text) or text in ("star", "*"):
            return "key_star"
        if re.search(r"\bkey\s*(?:hash|pound|#)\b", text) or text in ("hash", "#"):
            return "key_hash"
        m = re.search(r"\bkey\s*(f[1-3]|[0-9])\b", text)
        if m:
            return f"key_{m.group(1)}"
    return None


def _match_binary_sensor(desc: EntityDescriptor) -> str | None:
    """Match an ESPHome binary_sensor entity to a Micron logical slot."""
    display, obj, uid = _text_haystack(desc)
    candidates = [t for t in (display, obj, uid) if t]

    # 1. Numbered zones 1..16 (check before partition letters so "zone 1" wins cleanly)
    for text in candidates:
        m = re.search(r"\bzone\s*(1[0-6]|[1-9])\b", text)
        if m:
            return f"zone{m.group(1)}"
        m = re.search(r"\bzone(1[0-6]|[1-9])\b", text)
        if m:
            return f"zone{m.group(1)}"

    # 2. Partitions A..D ("Partition A Armed", "Zone A Indicator", "zoneA")
    for text in candidates:
        m = re.search(r"\b(?:partition|zone)\s*([abcd])\b", text)
        if m:
            return f"zone{m.group(1).upper()}"
        m = re.search(r"\bzone([abcd])\b", text)
        if m:
            return f"zone{m.group(1).upper()}"

    # 3. Per-partition beepers (beepA..D, plus legacy beep3->beepA, beep1->beepB)
    for text in candidates:
        m = re.search(r"\bbeep\s*([abcd])\b", text)
        if m:
            return f"beep{m.group(1).upper()}"
        m = re.search(r"\bbeep([abcd])\b", text)
        if m:
            return f"beep{m.group(1).upper()}"
        if re.search(r"\bbeep\s*3\b|\bbeep3\b", text):
            return "beepA_legacy"
        if re.search(r"\bbeep\s*1\b|\bbeep1\b", text):
            return "beepB_legacy"

    # 4. Optional PCF8574 expander connection & 8-channel inputs (output1..output8 / pgm1..8 / aux1..8)
    for text in candidates:
        if re.search(r"\bexpander\b.*\bconnected\b|\bconnected\b.*\bexpander\b|\bexpander\s+status\b", text):
            return "expander_connected"
        m = re.search(r"\b(?:output|out|pgm|aux)\s*([1-8])\b", text)
        if m:
            return f"output{m.group(1)}"
        m = re.search(r"\b(?:output|out|pgm|aux)([1-8])\b", text)
        if m:
            return f"output{m.group(1)}"

    # 5. System indicators
    for text in candidates:
        if re.search(r"\bconnected\b", text):
            return "connected"
        if re.search(r"\bbattery\b", text):
            return "battery"
        if re.search(r"\bnight\b", text):
            return "night"
        if re.search(r"\bsiren\b", text):
            return "siren"
        if re.search(r"\bfault\b|\btrouble\b", text):
            return "fault"
        if re.search(r"\btriggered\b|\balarm\s+bell\b|\bbell\b", text) or text == "alarm":
            return "alarm"
        if re.search(r"\bac\s*mains\b|\bmains\b|\bm\s+indicator\b", text) or text in ("m", "alarm m"):
            return "m"
    return None


def _match_sensor(desc: EntityDescriptor) -> str | None:
    """Match an ESPHome text_sensor (HA domain 'sensor') to keypad/keypadhex/status."""
    display, obj, uid = _text_haystack(desc)
    candidates = [t for t in (display, obj, uid) if t]
    for text in candidates:
        if re.search(r"\bkeypad\s*hex\b|\bkeypadhex\b", text):
            return "keypadhex"
    for text in candidates:
        if re.search(r"\bkeypad\b", text) and not re.search(r"\bcommand\b", text):
            return "keypad"
    for text in candidates:
        if re.search(r"\bstatus\b", text) and not re.search(r"\bsiren\b", text):
            return "status"
    return None


def _match_text(desc: EntityDescriptor) -> str | None:
    """Match an ESPHome text entity for sending keypad command strings."""
    display, obj, uid = _text_haystack(desc)
    candidates = [t for t in (display, obj, uid) if t]
    for text in candidates:
        if re.search(r"\bkeypad\b|\bcommand\b|\bkeys\b", text):
            return "keypad_command"
    return None


def discover_micron_entities(entries: Iterable[EntityDescriptor]) -> dict[str, str]:
    """Build a logical slot -> entity_id mapping from a device's entity entries."""
    discovered: dict[str, str] = {}
    legacy_beeps: dict[str, str] = {}

    for desc in entries:
        slot: str | None = None
        if desc.domain == "binary_sensor":
            slot = _match_binary_sensor(desc)
        elif desc.domain == "sensor":
            slot = _match_sensor(desc)
        elif desc.domain == "text":
            slot = _match_text(desc)
        elif desc.domain == "button":
            slot = _match_button_key(desc)

        if not slot:
            continue

        if slot == "beepA_legacy":
            legacy_beeps.setdefault("beepA", desc.entity_id)
        elif slot == "beepB_legacy":
            legacy_beeps.setdefault("beepB", desc.entity_id)
        else:
            discovered.setdefault(slot, desc.entity_id)

    # Apply legacy beep3 -> beepA and beep1 -> beepB fallbacks if native slots absent
    for slot, entity_id in legacy_beeps.items():
        discovered.setdefault(slot, entity_id)

    return discovered


def infer_panel_type(entity_map: dict[str, str], raw_status: str | None = None) -> str:
    """Infer whether the connected Micron panel is 8-zone or 16-zone."""
    if raw_status and ("A:" in raw_status and "B:" in raw_status):
        return PANEL_TYPE_16ZONE
    sixteen_zone_markers = (
        "zone9",
        "zone10",
        "zone11",
        "zone12",
        "zone13",
        "zone14",
        "zone15",
        "zone16",
        "zoneC",
        "zoneD",
        "beepC",
        "beepD",
    )
    if any(k in entity_map for k in sixteen_zone_markers):
        return PANEL_TYPE_16ZONE
    return PANEL_TYPE_8ZONE


def parse_key_sequence(sequence: str) -> list[str]:
    """Tokenize a Micron key sequence string into discrete keypad tokens.

    Examples:
      "1234#"   -> ["1", "2", "3", "4", "#"]
      "F1"      -> ["F1"]
      "1234 F2" -> ["1", "2", "3", "4", "F2"]
    """
    tokens: list[str] = []
    text = sequence.strip().upper()
    i = 0
    while i < len(text):
        ch = text[i]
        if ch.isspace() or ch == ",":
            i += 1
            continue
        if ch == "F" and i + 1 < len(text) and text[i + 1] in ("1", "2", "3"):
            tokens.append(f"F{text[i + 1]}")
            i += 2
            continue
        if ch in "0123456789*#":
            tokens.append(ch)
        i += 1
    return tokens


def key_token_to_button_slot(token: str) -> str | None:
    """Map a parsed key token ('0'-'9', '*', '#', 'F1'-'F3') to its button slot."""
    if token == "*":
        return "key_star"
    if token == "#":
        return "key_hash"
    if token in ("0", "1", "2", "3", "4", "5", "6", "7", "8", "9"):
        return f"key_{token}"
    if token in ("F1", "F2", "F3"):
        return f"key_{token.lower()}"
    return None
