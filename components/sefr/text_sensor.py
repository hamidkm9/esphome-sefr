import esphome.codegen as cg
from esphome.components import text_sensor
import esphome.config_validation as cv

from . import CONF_SEFR_ID, SEFRComponent

DEPENDENCIES = ["sefr"]

CONF_PREDICTION = "prediction"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_SEFR_ID): cv.use_id(SEFRComponent),
        cv.Required(CONF_PREDICTION): text_sensor.text_sensor_schema(
            icon="mdi:tag-search"
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_SEFR_ID])
    sens = await text_sensor.new_text_sensor(config[CONF_PREDICTION])
    cg.add(parent.set_prediction_text_sensor(sens))
