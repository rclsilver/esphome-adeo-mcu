#pragma once

#include <functional>

#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"

namespace esphome {
namespace adeo_mcu {

/// Hub component talking to the Adeo ceiling fan + light MCU over UART.
///
/// The hub owns the framing/CRC logic and the last known device state. Platform
/// components (light, fan) push commands through write_light()/write_fan() and
/// subscribe to state updates coming back from the MCU (e.g. when the physical
/// remote is used) via the add_on_*_state_callback() helpers. This keeps the hub
/// fully decoupled from the light/fan platform classes.
class AdeoMcu : public Component, public uart::UARTDevice {
 public:
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  /// Send the desired light state to the MCU. Only the values that differ from the
  /// last known state are transmitted.
  void write_light(bool state, uint8_t brightness, uint32_t color_temperature_kelvin);
  /// Send the desired fan state to the MCU. Only the values that differ from the
  /// last known state are transmitted.
  void write_fan(bool state, uint8_t speed_percent, bool breeze, bool reverse);

  void add_on_light_state_callback(std::function<void(bool, uint8_t, uint32_t)> &&callback) {
    this->light_callback_.add(std::move(callback));
  }
  void add_on_fan_state_callback(std::function<void(bool, uint8_t, bool, bool)> &&callback) {
    this->fan_callback_.add(std::move(callback));
  }

 protected:
  /// Consume complete frames from the receive buffer and dispatch them.
  void parse_buffer_();
  /// Decode a single validated frame and notify the relevant listeners.
  void handle_frame_(uint16_t type, const uint8_t *payload, uint32_t length);
  /// Build and transmit a frame with the given type and payload.
  void send_frame_(uint16_t type, const uint8_t *payload, uint8_t length);
  static uint8_t crc8_(const uint8_t *data, size_t length);

  static const uint8_t RX_BUFFER_SIZE = 64;
  uint8_t rx_buffer_[RX_BUFFER_SIZE];
  uint8_t rx_count_{0};

  // Last known device state, used to avoid echoing unchanged values back to the MCU
  // (which would otherwise create a feedback loop when the device echoes our commands).
  bool light_power_{false};
  uint8_t light_brightness_{0};
  uint32_t light_color_temperature_kelvin_{4000};
  bool fan_power_{false};
  uint8_t fan_speed_percent_{0};
  bool fan_breeze_{false};
  bool fan_reverse_{false};

  CallbackManager<void(bool, uint8_t, uint32_t)> light_callback_{};
  CallbackManager<void(bool, uint8_t, bool, bool)> fan_callback_{};
};

}  // namespace adeo_mcu
}  // namespace esphome
