import esphome.codegen as cg
from esphome.components import ble_client, time
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_TIME_ID
from esphome.types import ConfigType

CODEOWNERS = ["@skitchbeatz"]
DEPENDENCIES = ["ble_client"]
MULTI_CONF = True

CONF_CONCEPT2_PM5_ID = "concept2_pm5_id"
CONF_DIRECT_CHARACTERISTICS = "direct_characteristics"
CONF_CLEAR_ON_DISCONNECT = "clear_on_disconnect"
CONF_SYNC_TIME = "sync_time"
CONF_PERSISTENT_CONNECTION = "persistent_connection"
CONF_IDLE_TERMINATE_TIMEOUT = "idle_terminate_timeout"
CONF_IDLE_DISCONNECT_TIMEOUT = "idle_disconnect_timeout"
CONF_IDLE_COOLDOWN = "idle_cooldown"
CONF_BATTERY_POLL_INTERVAL = "battery_poll_interval"
CONF_ODOMETER_POLL_INTERVAL = "odometer_poll_interval"
CONF_HRM_POLL_INTERVAL = "hrm_poll_interval"

concept2_pm5_ns = cg.esphome_ns.namespace("concept2_pm5")
Concept2PM5 = concept2_pm5_ns.class_(
    "Concept2PM5", ble_client.BLEClientNode, cg.PollingComponent
)

CONCEPT2_PM5_CHILD_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_CONCEPT2_PM5_ID): cv.use_id(Concept2PM5),
    }
)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(Concept2PM5),
            cv.Optional(CONF_TIME_ID): cv.use_id(time.RealTimeClock),
            cv.Optional(CONF_SYNC_TIME, default=True): cv.boolean,
            cv.Optional(CONF_DIRECT_CHARACTERISTICS, default=True): cv.boolean,
            cv.Optional(CONF_CLEAR_ON_DISCONNECT, default=True): cv.boolean,
            cv.Optional(CONF_PERSISTENT_CONNECTION, default=False): cv.boolean,
            cv.Optional(
                CONF_IDLE_TERMINATE_TIMEOUT, default="15min"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(
                CONF_IDLE_DISCONNECT_TIMEOUT, default="15min"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(
                CONF_IDLE_COOLDOWN, default="90s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(
                CONF_BATTERY_POLL_INTERVAL, default="60s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(
                CONF_ODOMETER_POLL_INTERVAL, default="300s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(
                CONF_HRM_POLL_INTERVAL, default="30s"
            ): cv.positive_time_period_milliseconds,
        }
    )
    .extend(ble_client.BLE_CLIENT_SCHEMA)
    .extend(cv.polling_component_schema("1s"))
)


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await ble_client.register_ble_node(var, config)

    cg.add(var.set_direct_characteristics(config[CONF_DIRECT_CHARACTERISTICS]))
    cg.add(var.set_clear_on_disconnect(config[CONF_CLEAR_ON_DISCONNECT]))
    cg.add(var.set_sync_time_enabled(config[CONF_SYNC_TIME]))
    cg.add(var.set_persistent_connection(config[CONF_PERSISTENT_CONNECTION]))
    cg.add(var.set_idle_terminate_timeout(config[CONF_IDLE_TERMINATE_TIMEOUT]))
    cg.add(var.set_idle_disconnect_timeout(config[CONF_IDLE_DISCONNECT_TIMEOUT]))
    cg.add(var.set_idle_cooldown(config[CONF_IDLE_COOLDOWN]))
    cg.add(var.set_battery_poll_interval(config[CONF_BATTERY_POLL_INTERVAL]))
    cg.add(var.set_odometer_poll_interval(config[CONF_ODOMETER_POLL_INTERVAL]))
    cg.add(var.set_hrm_poll_interval(config[CONF_HRM_POLL_INTERVAL]))

    if time_id := config.get(CONF_TIME_ID):
        time_var = await cg.get_variable(time_id)
        cg.add(var.set_time_id(time_var))
