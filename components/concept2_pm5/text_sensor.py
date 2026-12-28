import esphome.codegen as cg
from esphome.components import text_sensor
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_DIAGNOSTIC
from esphome.types import ConfigType

from . import CONCEPT2_PM5_CHILD_SCHEMA, CONF_CONCEPT2_PM5_ID

DEPENDENCIES = ["concept2_pm5"]

TEXT_SENSOR_DEFS = {
    "workout_state": dict(icon="mdi:state-machine"),
    "rowing_state": dict(icon="mdi:rowing"),
    "stroke_state": dict(icon="mdi:waveform"),
    "workout_type": dict(icon="mdi:clipboard-text-outline"),
    "interval_type": dict(icon="mdi:timeline-clock-outline"),
    "erg_machine_type": dict(
        icon="mdi:rowing", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
    ),
    "pace_formatted": dict(icon="mdi:timer-outline"),
    "avg_pace_formatted": dict(icon="mdi:timer-outline"),
    "eow_workout_type": dict(icon="mdi:clipboard-check-outline"),
    "eow_avg_pace_formatted": dict(icon="mdi:timer-check-outline"),
    "hrm_device_type": dict(
        icon="mdi:heart-settings", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
    ),
    "model_number": dict(
        icon="mdi:information-outline", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
    ),
    "serial_number": dict(
        icon="mdi:barcode", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
    ),
    "hardware_revision": dict(
        icon="mdi:chip", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
    ),
    "firmware_revision": dict(
        icon="mdi:update", entity_category=ENTITY_CATEGORY_DIAGNOSTIC
    ),
}

CONFIG_SCHEMA = CONCEPT2_PM5_CHILD_SCHEMA.extend(
    {
        cv.Optional(key): text_sensor.text_sensor_schema(**kwargs)
        for key, kwargs in TEXT_SENSOR_DEFS.items()
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_CONCEPT2_PM5_ID])
    for key in TEXT_SENSOR_DEFS:
        if ts_config := config.get(key):
            ts = await text_sensor.new_text_sensor(ts_config)
            cg.add(getattr(hub, f"set_{key}_text_sensor")(ts))
