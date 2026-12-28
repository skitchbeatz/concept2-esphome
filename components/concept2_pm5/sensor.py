import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    DEVICE_CLASS_BATTERY,
    DEVICE_CLASS_DISTANCE,
    DEVICE_CLASS_DURATION,
    DEVICE_CLASS_ENERGY,
    DEVICE_CLASS_POWER,
    DEVICE_CLASS_SPEED,
    ENTITY_CATEGORY_DIAGNOSTIC,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_BEATS_PER_MINUTE,
    UNIT_METER,
    UNIT_PERCENT,
    UNIT_SECOND,
    UNIT_WATT,
)
from esphome.types import ConfigType

from . import CONCEPT2_PM5_CHILD_SCHEMA, CONF_CONCEPT2_PM5_ID

DEPENDENCIES = ["concept2_pm5"]

# Sensor schema definitions: (yaml_key, sensor_schema kwargs)
SENSOR_DEFS = {
    # Live 0x0031
    "elapsed_time": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:timer-outline",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "distance": dict(
        unit_of_measurement=UNIT_METER,
        icon="mdi:map-marker-distance",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "drag_factor": dict(
        icon="mdi:fan",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "total_work_distance": dict(
        unit_of_measurement=UNIT_METER,
        icon="mdi:map-marker-distance",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "workout_duration": dict(
        icon="mdi:ruler",
        accuracy_decimals=1,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    # Live 0x0032
    "speed": dict(
        unit_of_measurement="m/s",
        icon="mdi:speedometer",
        accuracy_decimals=2,
        device_class=DEVICE_CLASS_SPEED,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "stroke_rate": dict(
        unit_of_measurement="spm",
        icon="mdi:sync",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "heart_rate": dict(
        unit_of_measurement=UNIT_BEATS_PER_MINUTE,
        icon="mdi:heart-pulse",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "pace_500m": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:run-fast",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "avg_pace_500m": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:run",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "rest_distance": dict(
        unit_of_measurement=UNIT_METER,
        icon="mdi:map-marker-off-outline",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "rest_time": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:timer-sand",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    # Power & calories (0x0032 / 0x0033 / 0x0036)
    "power": dict(
        unit_of_measurement=UNIT_WATT,
        icon="mdi:flash",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_POWER,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "avg_power": dict(
        unit_of_measurement=UNIT_WATT,
        icon="mdi:flash-outline",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_POWER,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "split_avg_power": dict(
        unit_of_measurement=UNIT_WATT,
        icon="mdi:flash-outline",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_POWER,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "split_avg_pace_500m": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:run",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "split_avg_calories": dict(
        unit_of_measurement="kcal",
        icon="mdi:fire",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_ENERGY,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "total_calories": dict(
        unit_of_measurement="kcal",
        icon="mdi:fire",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_ENERGY,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "calories_per_hour": dict(
        unit_of_measurement="kcal/h",
        icon="mdi:fire-circle",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "interval_count": dict(
        icon="mdi:counter",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    # Stroke biomechanics (0x0035 / 0x0036)
    "stroke_count": dict(
        icon="mdi:counter",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "drive_length": dict(
        unit_of_measurement=UNIT_METER,
        icon="mdi:arrow-expand-horizontal",
        accuracy_decimals=2,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "drive_time": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:timer",
        accuracy_decimals=2,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "recovery_time": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:timer-sand",
        accuracy_decimals=2,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "stroke_distance": dict(
        unit_of_measurement=UNIT_METER,
        icon="mdi:arrow-expand-horizontal",
        accuracy_decimals=2,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "peak_drive_force": dict(
        unit_of_measurement="lbf",
        icon="mdi:weight-lifter",
        accuracy_decimals=1,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "avg_drive_force": dict(
        unit_of_measurement="lbf",
        icon="mdi:weight",
        accuracy_decimals=1,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "force_ratio": dict(
        icon="mdi:chart-bell-curve-cumulative",
        accuracy_decimals=2,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "work_per_stroke": dict(
        unit_of_measurement="J",
        icon="mdi:lightning-bolt",
        accuracy_decimals=1,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "projected_work_time": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:clock-outline",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "projected_work_distance": dict(
        unit_of_measurement=UNIT_METER,
        icon="mdi:map-marker-distance",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    # Splits (0x0037 / 0x0038)
    "last_split_time": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:clock-outline",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "last_split_distance": dict(
        unit_of_measurement=UNIT_METER,
        icon="mdi:map-marker-path",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "last_split_number": dict(
        icon="mdi:counter",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "last_split_avg_pace_500m": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:run",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "last_split_avg_power": dict(
        unit_of_measurement=UNIT_WATT,
        icon="mdi:flash",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_POWER,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "last_split_avg_stroke_rate": dict(
        unit_of_measurement="spm",
        icon="mdi:sync",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "last_split_work_heart_rate": dict(
        unit_of_measurement=UNIT_BEATS_PER_MINUTE,
        icon="mdi:heart-pulse",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "last_split_rest_heart_rate": dict(
        unit_of_measurement=UNIT_BEATS_PER_MINUTE,
        icon="mdi:heart-pulse",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "last_split_calories": dict(
        unit_of_measurement="kcal",
        icon="mdi:fire",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_ENERGY,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "last_split_avg_drag_factor": dict(
        icon="mdi:fan",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    # End-of-workout summary (0x0039 / 0x003A)
    "eow_elapsed_time": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:timer-check-outline",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_distance": dict(
        unit_of_measurement=UNIT_METER,
        icon="mdi:flag-checkered",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_avg_stroke_rate": dict(
        unit_of_measurement="spm",
        icon="mdi:sync",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_avg_pace_500m": dict(
        unit_of_measurement=UNIT_SECOND,
        icon="mdi:run",
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_avg_power": dict(
        unit_of_measurement=UNIT_WATT,
        icon="mdi:flash",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_POWER,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_total_calories": dict(
        unit_of_measurement="kcal",
        icon="mdi:fire",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_ENERGY,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_avg_calories_per_hour": dict(
        unit_of_measurement="kcal/h",
        icon="mdi:fire-circle",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_avg_drag_factor": dict(
        icon="mdi:fan",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_ending_heart_rate": dict(
        unit_of_measurement=UNIT_BEATS_PER_MINUTE,
        icon="mdi:heart-pulse",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_avg_heart_rate": dict(
        unit_of_measurement=UNIT_BEATS_PER_MINUTE,
        icon="mdi:heart-pulse",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_min_heart_rate": dict(
        unit_of_measurement=UNIT_BEATS_PER_MINUTE,
        icon="mdi:heart-pulse",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_max_heart_rate": dict(
        unit_of_measurement=UNIT_BEATS_PER_MINUTE,
        icon="mdi:heart-pulse",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_recovery_heart_rate": dict(
        unit_of_measurement=UNIT_BEATS_PER_MINUTE,
        icon="mdi:heart-pulse",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    "eow_split_count": dict(
        icon="mdi:counter",
        accuracy_decimals=0,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
    # CSAFE diagnostics
    "battery_level": dict(
        unit_of_measurement=UNIT_PERCENT,
        icon="mdi:battery",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_BATTERY,
        state_class=STATE_CLASS_MEASUREMENT,
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
    ),
    "odometer": dict(
        unit_of_measurement=UNIT_METER,
        icon="mdi:counter",
        accuracy_decimals=0,
        device_class=DEVICE_CLASS_DISTANCE,
        state_class=STATE_CLASS_TOTAL_INCREASING,
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
    ),
    "hrm_manufacturer_id": dict(
        icon="mdi:factory",
        accuracy_decimals=0,
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
    ),
    "hrm_belt_id": dict(
        icon="mdi:identifier",
        accuracy_decimals=0,
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
    ),
}

CONFIG_SCHEMA = CONCEPT2_PM5_CHILD_SCHEMA.extend(
    {
        cv.Optional(key): sensor.sensor_schema(**kwargs)
        for key, kwargs in SENSOR_DEFS.items()
    }
)


async def to_code(config: ConfigType) -> None:
    hub = await cg.get_variable(config[CONF_CONCEPT2_PM5_ID])
    for key in SENSOR_DEFS:
        if sensor_config := config.get(key):
            sens = await sensor.new_sensor(sensor_config)
            cg.add(getattr(hub, f"set_{key}_sensor")(sens))
