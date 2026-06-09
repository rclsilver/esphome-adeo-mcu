#include "adeo_mcu_fan.h"

#include "esphome/core/log.h"

namespace esphome {
namespace adeo_mcu {

static const char *const TAG = "adeo_mcu.fan";

static const int SPEED_COUNT = 6;
static const char *const PRESET_BREEZE = "Breeze";

void AdeoMcuFan::setup() {
  this->set_supported_preset_modes({PRESET_BREEZE});
  this->parent_->add_on_fan_state_callback([this](bool state, uint8_t speed_percent, bool breeze, bool reverse) {
    this->update_from_device_(state, speed_percent, breeze, reverse);
  });
}

fan::FanTraits AdeoMcuFan::get_traits() {
  auto traits = fan::FanTraits();
  traits.set_speed(true);
  traits.set_supported_speed_count(SPEED_COUNT);
  traits.set_direction(true);
  // Preset modes are registered in setup() on the Fan base; wire them into the traits.
  this->wire_preset_modes_(traits);
  return traits;
}

void AdeoMcuFan::control(const fan::FanCall &call) {
  if (call.get_state().has_value())
    this->state = *call.get_state();
  if (call.get_speed().has_value())
    this->speed = *call.get_speed();
  if (call.get_direction().has_value())
    this->direction = *call.get_direction();
  // Applies the requested preset mode, and clears it when a speed is set (per the fan convention).
  this->apply_preset_mode_(call);
  if (this->state && this->speed < 1)
    this->speed = 1;

  uint8_t speed_percent = static_cast<uint8_t>(this->speed * 100 / SPEED_COUNT);
  bool breeze = this->has_preset_mode();  // "Breeze" is the only supported preset.
  bool reverse = this->direction == fan::FanDirection::REVERSE;
  this->parent_->write_fan(this->state, speed_percent, breeze, reverse);
  this->publish_state();
}

void AdeoMcuFan::update_from_device_(bool state, uint8_t speed_percent, bool breeze, bool reverse) {
  this->state = state;
  if (speed_percent > 0)
    this->speed = (speed_percent * SPEED_COUNT + 50) / 100;
  if (this->speed < 1)
    this->speed = 1;
  if (this->speed > SPEED_COUNT)
    this->speed = SPEED_COUNT;
  this->direction = reverse ? fan::FanDirection::REVERSE : fan::FanDirection::FORWARD;
  if (breeze) {
    this->set_preset_mode_(PRESET_BREEZE);
  } else {
    this->clear_preset_mode_();
  }
  this->publish_state();
}

}  // namespace adeo_mcu
}  // namespace esphome
