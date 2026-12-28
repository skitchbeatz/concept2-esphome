import esphome.codegen as cg
from esphome.components import button
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_CONFIG
from esphome.types import ConfigType

from . import CONCEPT2_PM5_CHILD_SCHEMA, CONF_CONCEPT2_PM5_ID, concept2_pm5_ns

DEPENDENCIES = ["concept2_pm5"]

Concept2PM5Button = concept2_pm5_ns.class_("Concept2PM5Button", button.Button)
Concept2PM5ButtonAction = concept2_pm5_ns.enum("Concept2PM5ButtonAction", is_class=True)

BUTTON_DEFS = {
    "terminate_workout": (
        Concept2PM5ButtonAction.TERMINATE_WORKOUT,
        dict(icon="mdi:stop-circle-outline"),
    ),
    "sync_time": (
        Concept2PM5ButtonAction.SYNC_TIME,
        dict(icon="mdi:clock-check-outline", entity_category=ENTITY_CATEGORY_CONFIG),
    ),
    "start_just_row": (
        Concept2PM5ButtonAction.START_JUST_ROW,
        dict(icon="mdi:play-circle-outline"),
    ),
    "start_2000m": (
        Concept2PM5ButtonAction.START_2000M,
        dict(icon="mdi:flag-outline"),
    ),
    "start_5000m": (
        Concept2PM5ButtonAction.START_5000M,
        dict(icon="mdi:flag-variant-outline"),
    ),
    "start_30min": (
        Concept2PM5ButtonAction.START_30MIN,
        dict(icon="mdi:timer-play-outline"),
    ),
}

CONFIG_SCHEMA = CONCEPT2_PM5_CHILD_SCHEMA.extend(
    {
        cv.Optional(key): button.button_schema(Concept2PM5Button, **kwargs)
        for key, (_action, kwargs) in BUTTON_DEFS.items()
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_CONCEPT2_PM5_ID])
    for key, (action, _kwargs) in BUTTON_DEFS.items():
        if btn_config := config.get(key):
            btn = await button.new_button(btn_config)
            await cg.register_parented(btn, hub)
            cg.add(btn.set_action(action))
