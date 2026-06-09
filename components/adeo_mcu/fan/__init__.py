import esphome.codegen as cg
from esphome.components import fan
import esphome.config_validation as cv

from .. import CONF_ADEO_MCU_ID, AdeoMcu, adeo_mcu_ns

DEPENDENCIES = ["adeo_mcu"]

AdeoMcuFan = adeo_mcu_ns.class_("AdeoMcuFan", cg.Component, fan.Fan)

CONFIG_SCHEMA = fan.fan_schema(AdeoMcuFan).extend(
    {
        cv.GenerateID(CONF_ADEO_MCU_ID): cv.use_id(AdeoMcu),
    }
)


async def to_code(config):
    var = await fan.new_fan(config)
    await cg.register_component(var, config)
    parent = await cg.get_variable(config[CONF_ADEO_MCU_ID])
    cg.add(var.set_parent(parent))
