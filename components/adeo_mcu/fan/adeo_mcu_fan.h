#pragma once

#include "esphome/components/fan/fan.h"
#include "esphome/core/component.h"

#include "../adeo_mcu.h"

namespace esphome {
namespace adeo_mcu {

class AdeoMcuFan : public Component, public fan::Fan {
 public:
  void setup() override;
  void set_parent(AdeoMcu *parent) { this->parent_ = parent; }

  fan::FanTraits get_traits() override;

 protected:
  void control(const fan::FanCall &call) override;
  /// Apply a state update received from the MCU to the ESPHome fan entity.
  void update_from_device_(bool state, uint8_t speed_percent, bool breeze, bool reverse);

  AdeoMcu *parent_{nullptr};
};

}  // namespace adeo_mcu
}  // namespace esphome
