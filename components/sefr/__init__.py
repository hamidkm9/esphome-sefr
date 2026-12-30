"""SEFR: learn to classify sensor readings on the device, in one pass."""

from esphome import automation, preferences
import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_RESTORE
from esphome.core import CORE

CODEOWNERS = ["@hamidkm9"]
AUTO_LOAD = ["sensor"]
MULTI_CONF = True

CONF_SEFR_ID = "sefr_id"
CONF_INPUTS = "inputs"
CONF_CLASSES = "classes"
CONF_CLASS = "class"

# Release of the SEFR library on the PlatformIO registry (hamid9/SEFR)
SEFR_LIBRARY = "hamid9/SEFR"
SEFR_LIBRARY_VERSION = "1.0.1"

MAX_INPUTS = 64
MAX_CLASSES = 32


def model_bytes(num_inputs: int, num_classes: int) -> int:
    """Size of SEFR<num_inputs, num_classes>, which is saved byte for byte.

    sefr_component.h checks this against sizeof() at compile time.
    """
    n, k = num_inputs, num_classes
    return 4 * (2 * k * n + 2 * n + 2 * k * k + 4 * k + 2)


sefr_ns = cg.esphome_ns.namespace("sefr")
SEFRComponent = sefr_ns.class_("SEFRComponent", cg.PollingComponent)
SEFRModel = sefr_ns.class_("SEFRModel", SEFRComponent)

LearnAction = sefr_ns.class_("LearnAction", automation.Action)
TeachAction = sefr_ns.class_("TeachAction", automation.Action)
StopTeachingAction = sefr_ns.class_("StopTeachingAction", automation.Action)
ResetAction = sefr_ns.class_("ResetAction", automation.Action)


def _check_saved_size(config):
    """Platforms that cap a single saved value; ESPHome itself checks the ESP8266."""
    if not config[CONF_RESTORE]:
        return config
    if CORE.is_host:
        limit, platform = 255, "the host platform"
    elif CORE.is_rp2:
        limit, platform = 511, "the RP2040 and RP2350"
    else:
        return config
    size = model_bytes(len(config[CONF_INPUTS]), len(config[CONF_CLASSES]))
    if size > limit:
        raise cv.Invalid(
            f"The saved model takes {size} bytes and {platform} can save at most {limit}. "
            f"Use fewer inputs or classes, or set '{CONF_RESTORE}: false'."
        )
    return config


def _unique_classes(value):
    if len(set(value)) != len(value):
        raise cv.Invalid("Class names must be unique")
    return value


CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(SEFRComponent),
        cv.Required(CONF_INPUTS): cv.All(
            cv.ensure_list(cv.use_id(sensor.Sensor)), cv.Length(min=1, max=MAX_INPUTS)
        ),
        cv.Required(CONF_CLASSES): cv.All(
            cv.ensure_list(cv.string_strict),
            cv.Length(min=2, max=MAX_CLASSES),
            _unique_classes,
        ),
        cv.Optional(CONF_RESTORE, default=True): cv.boolean,
    }
).extend(cv.polling_component_schema("10s"))
CONFIG_SCHEMA = cv.All(CONFIG_SCHEMA, _check_saved_size)


async def to_code(config):
    num_inputs = len(config[CONF_INPUTS])
    classes = config[CONF_CLASSES]
    template_args = cg.TemplateArguments(num_inputs, len(classes))
    var = cg.Pvariable(
        config[CONF_ID], SEFRModel.new(template_args), SEFRModel.template(template_args)
    )
    await cg.register_component(var, config)

    for input_id in config[CONF_INPUTS]:
        cg.add(var.add_input(await cg.get_variable(input_id)))
    for name in classes:
        cg.add(var.add_class(name))
    cg.add(var.set_restore(config[CONF_RESTORE]))
    if config[CONF_RESTORE]:
        # Lets ESPHome check the fit in the small store the ESP8266 shares
        preferences.reserve_preferences(1, model_bytes(num_inputs, len(classes)), True)
    # New inputs or classes change the key, so an old model is not restored
    inputs = ",".join(input_id.id for input_id in config[CONF_INPUTS])
    cg.add(
        var.set_preference_key(
            f"sefr:{config[CONF_ID].id}:{inputs}:{','.join(classes)}"
        )
    )
    cg.add_library(SEFR_LIBRARY, SEFR_LIBRARY_VERSION)


SEFR_ACTION_SCHEMA = automation.maybe_simple_id(
    {cv.GenerateID(): cv.use_id(SEFRComponent)}
)

SEFR_CLASS_ACTION_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.use_id(SEFRComponent),
        cv.Required(CONF_CLASS): cv.templatable(cv.string),
    }
)


async def _class_action_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg)
    await cg.register_parented(var, config[CONF_ID])
    class_name = await cg.templatable(config[CONF_CLASS], args, cg.std_string)
    cg.add(var.set_class_name(class_name))
    return var


async def _simple_action_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg)
    await cg.register_parented(var, config[CONF_ID])
    return var


automation.register_action(
    "sefr.learn", LearnAction, SEFR_CLASS_ACTION_SCHEMA, synchronous=True
)(_class_action_to_code)
automation.register_action(
    "sefr.teach", TeachAction, SEFR_CLASS_ACTION_SCHEMA, synchronous=True
)(_class_action_to_code)
automation.register_action(
    "sefr.stop_teaching", StopTeachingAction, SEFR_ACTION_SCHEMA, synchronous=True
)(_simple_action_to_code)
automation.register_action(
    "sefr.reset", ResetAction, SEFR_ACTION_SCHEMA, synchronous=True
)(_simple_action_to_code)
