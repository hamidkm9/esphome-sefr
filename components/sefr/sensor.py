import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_DIAGNOSTIC, STATE_CLASS_MEASUREMENT

from . import CONF_SEFR_ID, SEFRComponent

DEPENDENCIES = ["sefr"]

CONF_SAMPLES = "samples"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_SEFR_ID): cv.use_id(SEFRComponent),
        cv.Required(CONF_SAMPLES): sensor.sensor_schema(
            accuracy_decimals=0,
            icon="mdi:counter",
            state_class=STATE_CLASS_MEASUREMENT,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_SEFR_ID])
    sens = await sensor.new_sensor(config[CONF_SAMPLES])
    cg.add(parent.set_samples_sensor(sens))
