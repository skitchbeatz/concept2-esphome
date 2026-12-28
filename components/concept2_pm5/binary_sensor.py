import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import (
    DEVICE_CLASS_CONNECTIVITY,
    DEVICE_CLASS_RUNNING,
    ENTITY_CATEGORY_DIAGNOSTIC,
)
from esphome.types import ConfigType

from . import CONCEPT2_PM5_CHILD_SCHEMA, CONF_CONCEPT2_PM5_ID

DEPENDENCIES = ["concept2_pm5"]

BINARY_SENSOR_DEFS = {
    "connected": dict(
        device_class=DEVICE_CLASS_CONNECTIVITY,
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
    ),
    "active": dict(
        device_class=DEVICE_CLASS_RUNNING,
        icon="mdi:rowing",
    ),
}

CONFIG_SCHEMA = CONCEPT2_PM5_CHILD_SCHEMA.extend(
    {
        cv.Optional(key): binary_sensor.binary_sensor_schema(**kwargs)
        for key, kwargs in BINARY_SENSOR_DEFS.items()
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_CONCEPT2_PM5_ID])
    for key in BINARY_SENSOR_DEFS:
        if bs_config := config.get(key):
            bs = await binary_sensor.new_binary_sensor(bs_config)
            cg.add(getattr(hub, f"set_{key}_binary_sensor")(bs))
