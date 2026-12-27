import logging
import os
import urllib.parse
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import automation
from esphome import pins
from esphome.components import binary_sensor, switch, text_sensor
from esphome.cpp_helpers import gpio_pin_expression

from esphome.const import (
    CONF_ID,
    CONF_CLOCK_PIN,
    CONF_DATA_PIN,
    DEVICE_CLASS_OCCUPANCY,
    DEVICE_CLASS_POWER,
    DEVICE_CLASS_PROBLEM,
    DEVICE_CLASS_SOUND,
    DEVICE_CLASS_CONNECTIVITY,
    ENTITY_CATEGORY_CONFIG,
    ENTITY_CATEGORY_DIAGNOSTIC,
)

_LOGGER = logging.getLogger(__name__)

CODEOWNERS = ["@muxa","@aschneemaier"]
AUTO_LOAD = ["binary_sensor", "switch", "text_sensor"]

micron_ns = cg.esphome_ns.namespace("micron")

MicronComponent = micron_ns.class_(
    "MicronComponent", cg.PollingComponent
)

MicronPartitionSwitch = micron_ns.class_("MicronPartitionSwitch", switch.Switch)
MicronPressAction = micron_ns.class_("MicronPressAction", automation.Action)

CONF_DATA_IN_PIN = "data_in_pin"
CONF_DATA_OUT_PIN = "data_out_pin"
CONF_SIREN_IN_PIN = "siren_in_pin"
CONF_SIREN_OUT_PIN = "siren_out_pin"
CONF_KEYPAD_PARTITIONS = "keypad_partitions"
CONF_KEYPAD_PARTITION_A = "keypad_partition_a"
CONF_KEYPAD_PARTITION_B = "keypad_partition_b"
CONF_KEYPAD_PARTITION_C = "keypad_partition_c"
CONF_KEYPAD_PARTITION_D = "keypad_partition_d"
CONF_WEB_UI = "web_ui"

CONF_PRESS_KEYS = "keys"

_PARTITION_BITS = {
    "A": 0x01,  # DIP 1 (C11)
    "B": 0x02,  # DIP 2 (C10)
    "C": 0x04,  # DIP 3 (C9)
    "D": 0x08,  # DIP 4 (C8)
}


def _validate_keypad_partitions(value):
    """Accept a list of partitions ([A, B, C, D]), string ("ABCD" / "A,B"), or 4-bit int (0..15)."""
    if isinstance(value, int) and not isinstance(value, bool):
        if 0 <= value <= 0x0F:
            return value
        raise cv.Invalid("keypad_partitions bitmask must be between 0 and 15 (0x00..0x0F)")
    if isinstance(value, str):
        cleaned = value.strip().upper()
        if cleaned in ("", "NONE"):
            return 0
        if cleaned == "ALL":
            return 0x0F
        tokens = [t for t in cleaned.replace(",", " ").split() if t]
        letters = []
        for tok in tokens:
            if tok in _PARTITION_BITS:
                letters.append(tok)
            else:
                letters.extend(list(tok))
        mask = 0
        for ch in letters:
            if ch not in _PARTITION_BITS:
                raise cv.Invalid(f"Invalid partition '{ch}' in keypad_partitions (expected A, B, C, D)")
            mask |= _PARTITION_BITS[ch]
        return mask
    if isinstance(value, (list, tuple)):
        mask = 0
        for item in value:
            key = str(item).strip().upper()
            if key not in _PARTITION_BITS:
                raise cv.Invalid(f"Invalid partition '{item}' in keypad_partitions (expected A, B, C, D)")
            mask |= _PARTITION_BITS[key]
        return mask
    raise cv.Invalid("keypad_partitions must be a list (e.g. [A, B, C, D]), string ('ABCD'), or int (0..15)")


def _fnv1a_32(text: str) -> int:
    h = 2166136261
    for b in text.encode("utf-8"):
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


CONF_CONNECTED = "connected"

CONF_M = "m"
CONF_BATTERY = "battery"
CONF_ALARM = "alarm"
CONF_FAULT = "fault"
CONF_ZONE_A = "zoneA"
CONF_ZONE_B = "zoneB"
CONF_ZONE_C = "zoneC"
CONF_ZONE_D = "zoneD"
CONF_BEEP_1 = "beep1"
CONF_BEEP_3 = "beep3"
CONF_BEEP_A = "beepA"
CONF_BEEP_B = "beepB"
CONF_BEEP_C = "beepC"
CONF_BEEP_D = "beepD"

CONF_ZONE_1 = "zone1"
CONF_ZONE_2 = "zone2"
CONF_ZONE_3 = "zone3"
CONF_ZONE_4 = "zone4"
CONF_ZONE_5 = "zone5"
CONF_ZONE_6 = "zone6"
CONF_ZONE_7 = "zone7"
CONF_ZONE_8 = "zone8"

CONF_ZONE_9 = "zone9"
CONF_ZONE_10 = "zone10"
CONF_ZONE_11 = "zone11"
CONF_ZONE_12 = "zone12"
CONF_ZONE_13 = "zone13"
CONF_ZONE_14 = "zone14"
CONF_ZONE_15 = "zone15"
CONF_ZONE_16 = "zone16"

CONF_KEYPAD = "keypad"
CONF_KEYPAD_HEX = "keypadhex"
CONF_STATUS = "status"
CONF_SIREN  = "siren"

CONF_NIGHT_ARMED = "night"
CONF_TEST_2 = "test2"

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(MicronComponent),
            cv.Required(CONF_CLOCK_PIN): cv.All(pins.internal_gpio_input_pin_schema),
            cv.Required(CONF_DATA_IN_PIN): cv.All(pins.internal_gpio_input_pin_schema),
            cv.Required(CONF_DATA_OUT_PIN): cv.All(pins.internal_gpio_output_pin_schema),
            cv.Optional(CONF_SIREN_IN_PIN): cv.All(pins.internal_gpio_input_pin_schema),
            cv.Optional(CONF_SIREN_OUT_PIN): cv.All(pins.internal_gpio_output_pin_schema),
            cv.Optional(CONF_WEB_UI, default=True): cv.boolean,
            cv.Optional(CONF_KEYPAD_PARTITIONS, default=0x0F): _validate_keypad_partitions,
            cv.Optional(CONF_KEYPAD_PARTITION_A): switch.switch_schema(
                MicronPartitionSwitch,
                entity_category=ENTITY_CATEGORY_CONFIG,
                icon="mdi:alpha-a-box-outline",
            ),
            cv.Optional(CONF_KEYPAD_PARTITION_B): switch.switch_schema(
                MicronPartitionSwitch,
                entity_category=ENTITY_CATEGORY_CONFIG,
                icon="mdi:alpha-b-box-outline",
            ),
            cv.Optional(CONF_KEYPAD_PARTITION_C): switch.switch_schema(
                MicronPartitionSwitch,
                entity_category=ENTITY_CATEGORY_CONFIG,
                icon="mdi:alpha-c-box-outline",
            ),
            cv.Optional(CONF_KEYPAD_PARTITION_D): switch.switch_schema(
                MicronPartitionSwitch,
                entity_category=ENTITY_CATEGORY_CONFIG,
                icon="mdi:alpha-d-box-outline",
            ),
            cv.Optional(CONF_CONNECTED): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_CONNECTIVITY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_M): binary_sensor.binary_sensor_schema(
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_BATTERY): binary_sensor.binary_sensor_schema(
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ALARM): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_PROBLEM,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_FAULT): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_PROBLEM,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_A): binary_sensor.binary_sensor_schema(
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_B): binary_sensor.binary_sensor_schema(
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_C): binary_sensor.binary_sensor_schema(
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_D): binary_sensor.binary_sensor_schema(
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_BEEP_1): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_SOUND,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_BEEP_3): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_SOUND,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_BEEP_A): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_SOUND,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_BEEP_B): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_SOUND,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_BEEP_C): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_SOUND,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_BEEP_D): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_SOUND,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_1): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_2): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_3): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_4): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_5): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_6): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_7): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_8): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_9): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_10): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_11): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_12): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_13): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_14): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_15): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_ZONE_16): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_KEYPAD): text_sensor.text_sensor_schema(
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                icon="mdi:dialpad"
            ),
            cv.Optional(CONF_KEYPAD_HEX): text_sensor.text_sensor_schema(
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                icon="mdi:hexadecimal"
            ),
            cv.Optional(CONF_STATUS): text_sensor.text_sensor_schema(
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
                icon="mdi:list-status"
            ),
            cv.Optional(CONF_SIREN): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_NIGHT_ARMED): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
            cv.Optional(CONF_TEST_2): binary_sensor.binary_sensor_schema(
                device_class = DEVICE_CLASS_OCCUPANCY,
                entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
            ),
        }
    ).extend(cv.polling_component_schema("60s"))#.extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):

    cg.add_global(micron_ns.using)

    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    pin_clock = await gpio_pin_expression(config[CONF_CLOCK_PIN])
    cg.add(var.set_pin_clock(pin_clock))
    pin_data = await gpio_pin_expression(config[CONF_DATA_IN_PIN])
    cg.add(var.set_pin_data(pin_data))
    pin_data_out = await gpio_pin_expression(config[CONF_DATA_OUT_PIN])
    cg.add(var.set_pin_data_out(pin_data_out))
    if CONF_SIREN_IN_PIN in config:
        pin_siren = await gpio_pin_expression(config[CONF_SIREN_IN_PIN])
        cg.add(var.set_pin_siren(pin_siren))
    if CONF_SIREN_OUT_PIN in config:
        pin_siren_out = await gpio_pin_expression(config[CONF_SIREN_OUT_PIN])
        cg.add(var.set_pin_siren_out(pin_siren_out))

    if not config[CONF_WEB_UI]:
        cg.add_define("MICRON_DISABLE_WEB_UI")

    cg.add(var.set_default_partition_mask(config[CONF_KEYPAD_PARTITIONS]))
    cg.add(var.set_preference_hash(_fnv1a_32(f"micron_keypad_partitions:{config[CONF_ID]}")))

    for idx, key in enumerate((
        CONF_KEYPAD_PARTITION_A,
        CONF_KEYPAD_PARTITION_B,
        CONF_KEYPAD_PARTITION_C,
        CONF_KEYPAD_PARTITION_D,
    )):
        if key in config:
            sw = await switch.new_switch(config[key])
            cg.add(sw.set_parent(var))
            cg.add(sw.set_partition_index(idx))
            cg.add(var.set_partition_switch(idx, sw))

    if CONF_CONNECTED in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_CONNECTED])
        cg.add(var.set_connected_binary_sensor(sens))

    if CONF_M in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_M])
        cg.add(var.set_m_binary_sensor(sens))

    if CONF_BATTERY in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_BATTERY])
        cg.add(var.set_battery_binary_sensor(sens))

    if CONF_ALARM in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ALARM])
        cg.add(var.set_alarm_binary_sensor(sens))

    if CONF_FAULT in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_FAULT])
        cg.add(var.set_fault_binary_sensor(sens))

    if CONF_ZONE_A in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_A])
        cg.add(var.set_zonea_binary_sensor(sens))

    if CONF_ZONE_B in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_B])
        cg.add(var.set_zoneb_binary_sensor(sens))

    if CONF_ZONE_C in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_C])
        cg.add(var.set_zonec_binary_sensor(sens))

    if CONF_ZONE_D in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_D])
        cg.add(var.set_zoned_binary_sensor(sens))

    if CONF_BEEP_1 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_BEEP_1])
        cg.add(var.set_beep1_binary_sensor(sens))

    if CONF_BEEP_3 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_BEEP_3])
        cg.add(var.set_beep3_binary_sensor(sens))

    if CONF_BEEP_A in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_BEEP_A])
        cg.add(var.set_beepa_binary_sensor(sens))

    if CONF_BEEP_B in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_BEEP_B])
        cg.add(var.set_beepb_binary_sensor(sens))

    if CONF_BEEP_C in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_BEEP_C])
        cg.add(var.set_beepc_binary_sensor(sens))

    if CONF_BEEP_D in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_BEEP_D])
        cg.add(var.set_beepd_binary_sensor(sens))

    if CONF_ZONE_1 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_1])
        cg.add(var.set_zone1_binary_sensor(sens))

    if CONF_ZONE_2 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_2])
        cg.add(var.set_zone2_binary_sensor(sens))

    if CONF_ZONE_3 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_3])
        cg.add(var.set_zone3_binary_sensor(sens))

    if CONF_ZONE_4 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_4])
        cg.add(var.set_zone4_binary_sensor(sens))

    if CONF_ZONE_5 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_5])
        cg.add(var.set_zone5_binary_sensor(sens))

    if CONF_ZONE_6 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_6])
        cg.add(var.set_zone6_binary_sensor(sens))

    if CONF_ZONE_7 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_7])
        cg.add(var.set_zone7_binary_sensor(sens))

    if CONF_ZONE_8 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_8])
        cg.add(var.set_zone8_binary_sensor(sens))

    if CONF_ZONE_9 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_9])
        cg.add(var.set_zone9_binary_sensor(sens))

    if CONF_ZONE_10 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_10])
        cg.add(var.set_zone10_binary_sensor(sens))

    if CONF_ZONE_11 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_11])
        cg.add(var.set_zone11_binary_sensor(sens))

    if CONF_ZONE_12 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_12])
        cg.add(var.set_zone12_binary_sensor(sens))

    if CONF_ZONE_13 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_13])
        cg.add(var.set_zone13_binary_sensor(sens))

    if CONF_ZONE_14 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_14])
        cg.add(var.set_zone14_binary_sensor(sens))

    if CONF_ZONE_15 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_15])
        cg.add(var.set_zone15_binary_sensor(sens))

    if CONF_ZONE_16 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_ZONE_16])
        cg.add(var.set_zone16_binary_sensor(sens))
        
    if CONF_KEYPAD in config:
        sens = await text_sensor.new_text_sensor(config[CONF_KEYPAD])
        cg.add(var.set_keypad_text_sensor(sens))

    if CONF_KEYPAD_HEX in config:
        sens = await text_sensor.new_text_sensor(config[CONF_KEYPAD_HEX])
        cg.add(var.set_keypadhex_text_sensor(sens))

    if CONF_STATUS in config:
        sens = await text_sensor.new_text_sensor(config[CONF_STATUS])
        cg.add(var.set_status_text_sensor(sens))

    if CONF_SIREN in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_SIREN])
        cg.add(var.set_siren_binary_sensor(sens))

    if CONF_NIGHT_ARMED in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_NIGHT_ARMED])
        cg.add(var.set_night_binary_sensor(sens))

    if CONF_TEST_2 in config:
        sens = await binary_sensor.new_binary_sensor(config[CONF_TEST_2])
        cg.add(var.set_test2_binary_sensor(sens))

    cg.add(var.dump_config())

@automation.register_action(
    "micron.press",
    MicronPressAction,
    cv.maybe_simple_value(
        {
            cv.GenerateID(): cv.use_id(MicronComponent),
            cv.Required(CONF_PRESS_KEYS): cv.string_strict,
        },
        key=CONF_PRESS_KEYS
    ),
    synchronous=True,
)
async def micron_press_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg, config[CONF_PRESS_KEYS])
    await cg.register_parented(var, config[CONF_ID])
    return var
