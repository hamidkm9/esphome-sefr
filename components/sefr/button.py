import esphome.codegen as cg
from esphome.components import button
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_CONFIG

from . import CONF_SEFR_ID, SEFRComponent, sefr_ns

DEPENDENCIES = ["sefr"]

CONF_RESET = "reset"

ResetButton = sefr_ns.class_("ResetButton", button.Button)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_SEFR_ID): cv.use_id(SEFRComponent),
        cv.Required(CONF_RESET): button.button_schema(
            ResetButton, icon="mdi:restore", entity_category=ENTITY_CATEGORY_CONFIG
        ),
    }
)


async def to_code(config):
    btn = await button.new_button(config[CONF_RESET])
    await cg.register_parented(btn, config[CONF_SEFR_ID])
