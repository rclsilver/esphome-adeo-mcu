#pragma once

#include "esphome/components/light/light_output.h"
#include "esphome/core/component.h"

#include "../adeo_mcu.h"

namespace esphome {
namespace adeo_mcu {

class AdeoMcuLight : public Component, public light::LightOutput {
 public:
  void setup() override;
  void set_parent(AdeoMcu *parent) { this->parent_ = parent; }

  light::LightTraits get_traits() override;
  void setup_state(light::LightState *state) override { this->state_ = state; }
  void write_state(light::LightState *state) override;

 protected:
  /// Apply a state update received from the MCU to the ESPHome light entity.
  void update_from_device_(bool state, uint8_t brightness, uint32_t color_temperature_kelvin);

  AdeoMcu *parent_{nullptr};
  light::LightState *state_{nullptr};
};

}  // namespace adeo_mcu
}  // namespace esphome
