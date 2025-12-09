import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.const import CONF_ID, CONF_NUMBER

CONF_FORWARD_PIN = "forward_pin"
CONF_REVERSE_PIN = "reverse_pin"

xmasdriver_ns = cg.esphome_ns.namespace("xmasdriver")
XmasDriver = xmasdriver_ns.class_("XmasDriver", cg.Component)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(XmasDriver),
            cv.Required(CONF_FORWARD_PIN): pins.gpio_output_pin_schema,
            cv.Required(CONF_REVERSE_PIN): pins.gpio_output_pin_schema,
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    forward_pin = await cg.gpio_pin_expression(config[CONF_FORWARD_PIN])
    cg.add(var.set_forward_pin(forward_pin))
    cg.add(var.set_forward_pin_number(config[CONF_FORWARD_PIN][CONF_NUMBER]))

    reverse_pin = await cg.gpio_pin_expression(config[CONF_REVERSE_PIN])
    cg.add(var.set_reverse_pin(reverse_pin))
    cg.add(var.set_reverse_pin_number(config[CONF_REVERSE_PIN][CONF_NUMBER]))
