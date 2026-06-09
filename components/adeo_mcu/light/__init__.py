import esphome.codegen as cg
from esphome.components import light
import esphome.config_validation as cv

from .. import CONF_ADEO_MCU_ID, AdeoMcu, adeo_mcu_ns

DEPENDENCIES = ["adeo_mcu"]

AdeoMcuLight = adeo_mcu_ns.class_("AdeoMcuLight", cg.Component, light.LightOutput)

CONFIG_SCHEMA = light.light_schema(AdeoMcuLight, light.LightType.BRIGHTNESS_ONLY).extend(
    {
        cv.GenerateID(CONF_ADEO_MCU_ID): cv.use_id(AdeoMcu),
    }
)


async def to_code(config):
    var = await light.new_light(config)
    await cg.register_component(var, config)
    parent = await cg.get_variable(config[CONF_ADEO_MCU_ID])
    cg.add(var.set_parent(parent))
