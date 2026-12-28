import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv
from esphome.types import ConfigType

from . import CONCEPT2_PM5_CHILD_SCHEMA, CONF_CONCEPT2_PM5_ID, concept2_pm5_ns

DEPENDENCIES = ["concept2_pm5"]

Concept2PM5BleSwitch = concept2_pm5_ns.class_("Concept2PM5BleSwitch", switch.Switch)

CONF_BLE_CONNECTION = "ble_connection"

CONFIG_SCHEMA = CONCEPT2_PM5_CHILD_SCHEMA.extend(
    {
        cv.Optional(CONF_BLE_CONNECTION): switch.switch_schema(
            Concept2PM5BleSwitch,
            icon="mdi:bluetooth-connect",
            block_inverted=True,
        ),
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_CONCEPT2_PM5_ID])
    if sw_config := config.get(CONF_BLE_CONNECTION):
        sw = await switch.new_switch(sw_config)
        await cg.register_parented(sw, hub)
        cg.add(hub.set_ble_connection_switch(sw))
