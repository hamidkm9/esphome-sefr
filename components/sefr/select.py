import esphome.codegen as cg
from esphome.components import select
import esphome.config_validation as cv
from esphome.const import CONF_ID, ENTITY_CATEGORY_CONFIG
from esphome.core import CORE
import esphome.final_validate as fv

from . import CONF_CLASSES, CONF_SEFR_ID, SEFRComponent, sefr_ns

DEPENDENCIES = ["sefr"]

CONF_TEACH = "teach"
CONF_OFF_OPTION = "off_option"

TeachSelect = sefr_ns.class_("TeachSelect", select.Select)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_SEFR_ID): cv.use_id(SEFRComponent),
        cv.Required(CONF_TEACH): select.select_schema(
            TeachSelect, icon="mdi:school", entity_category=ENTITY_CATEGORY_CONFIG
        ).extend({cv.Optional(CONF_OFF_OPTION, default="Off"): cv.string_strict}),
    }
)


def _hub_classes(full_config, sefr_id):
    """Class names of the sefr component with this id."""
    for hub in full_config.get("sefr", []):
        if hub[CONF_ID].id == sefr_id.id:
            return hub[CONF_CLASSES]
    raise cv.Invalid(f"No sefr component with id {sefr_id}")


def _final_validate(config):
    off_option = config[CONF_TEACH][CONF_OFF_OPTION]
    if off_option in _hub_classes(fv.full_config.get(), config[CONF_SEFR_ID]):
        raise cv.Invalid(
            f"'{off_option}' is also a class name; choose another {CONF_OFF_OPTION}"
        )


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    conf = config[CONF_TEACH]
    parent = await cg.get_variable(config[CONF_SEFR_ID])
    options = [conf[CONF_OFF_OPTION], *_hub_classes(CORE.config, config[CONF_SEFR_ID])]
    sel = await select.new_select(conf, options=options)
    await cg.register_parented(sel, parent)
    cg.add(parent.set_teach_select(sel))
