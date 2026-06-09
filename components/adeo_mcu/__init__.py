import esphome.codegen as cg
from esphome.components import uart
import esphome.config_validation as cv
from esphome.const import CONF_ID

CODEOWNERS = ["@rclsilver"]
DEPENDENCIES = ["uart"]
MULTI_CONF = True

adeo_mcu_ns = cg.esphome_ns.namespace("adeo_mcu")
AdeoMcu = adeo_mcu_ns.class_("AdeoMcu", cg.Component, uart.UARTDevice)

CONF_ADEO_MCU_ID = "adeo_mcu_id"

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(AdeoMcu),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(uart.UART_DEVICE_SCHEMA)
)

FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "adeo_mcu", require_tx=True, require_rx=True
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
