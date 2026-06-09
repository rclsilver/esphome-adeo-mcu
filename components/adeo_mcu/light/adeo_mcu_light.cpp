#include "adeo_mcu_light.h"

#include <cmath>

#include "esphome/components/light/light_state.h"
#include "esphome/core/log.h"

namespace esphome {
namespace adeo_mcu {

static const char *const TAG = "adeo_mcu.light";

// Color temperature range supported by the device.
static const float MIN_MIREDS = 153.846f;  // 6500 K
static const float MAX_MIREDS = 370.370f;  // 2700 K
static const uint32_t DEFAULT_KELVIN = 4000;

void AdeoMcuLight::setup() {
  this->parent_->add_on_light_state_callback(
      [this](bool state, uint8_t brightness, uint32_t color_temperature_kelvin) {
        this->update_from_device_(state, brightness, color_temperature_kelvin);
      });
}

light::LightTraits AdeoMcuLight::get_traits() {
  auto traits = light::LightTraits();
  traits.set_supported_color_modes({light::ColorMode::COLOR_TEMPERATURE});
  traits.set_min_mireds(MIN_MIREDS);
  traits.set_max_mireds(MAX_MIREDS);
  return traits;
}

void AdeoMcuLight::write_state(light::LightState *state) {
  auto values = state->current_values;
  bool on = values.get_state() > 0.0f;
  uint8_t brightness = static_cast<uint8_t>(roundf(values.get_brightness() * 100.0f));
  float mireds = values.get_color_temperature();
  uint32_t kelvin = mireds > 0.0f ? static_cast<uint32_t>(roundf(1000000.0f / mireds)) : DEFAULT_KELVIN;
  this->parent_->write_light(on, brightness, kelvin);
}

void AdeoMcuLight::update_from_device_(bool state, uint8_t brightness, uint32_t color_temperature_kelvin) {
  if (this->state_ == nullptr)
    return;
  auto call = this->state_->make_call();
  call.set_state(state);
  if (state) {
    call.set_brightness(brightness / 100.0f);
    call.set_color_temperature(1000000.0f / static_cast<float>(color_temperature_kelvin));
  }
  call.set_transition_length(0);
  call.perform();
}

}  // namespace adeo_mcu
}  // namespace esphome
