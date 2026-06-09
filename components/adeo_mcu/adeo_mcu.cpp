#include "adeo_mcu.h"

#include <cstring>

#include "esphome/core/log.h"

namespace esphome {
namespace adeo_mcu {

static const char *const TAG = "adeo_mcu";

// Frame layout: 0x55, 0x00, type (uint16 LE), length (uint32 LE), payload[length], crc8.
static const uint8_t FRAME_START = 0x55;
static const uint8_t FRAME_HEADER_SIZE = 8;
static const uint8_t FRAME_MAX_PAYLOAD = 32;

// Frame types.
static const uint16_t FRAME_LIGHT_POWER = 0x0001;
static const uint16_t FRAME_LIGHT_BRIGHTNESS = 0x0002;
static const uint16_t FRAME_LIGHT_COLOR_TEMPERATURE = 0x0012;
static const uint16_t FRAME_FAN_POWER = 0x0020;
static const uint16_t FRAME_FAN_SPEED = 0x0021;
static const uint16_t FRAME_FAN_BREEZE = 0x0023;
static const uint16_t FRAME_FAN_DIRECTION = 0x0024;

// First payload byte: the sub-channel the value applies to.
static const uint8_t CHANNEL_LIGHT = 0x01;
static const uint8_t CHANNEL_FAN = 0x02;

// Encoded payload values used by the protocol.
static const uint8_t FAN_POWER_ON = 0x04;
static const uint8_t FAN_BREEZE_ON = 0x02;

void AdeoMcu::loop() {
  while (this->available()) {
    uint8_t byte;
    this->read_byte(&byte);
    if (this->rx_count_ >= sizeof(this->rx_buffer_)) {
      // No valid frame found while the buffer is full: drop the oldest byte to resynchronise.
      memmove(this->rx_buffer_, this->rx_buffer_ + 1, sizeof(this->rx_buffer_) - 1);
      this->rx_count_--;
    }
    this->rx_buffer_[this->rx_count_++] = byte;
    this->parse_buffer_();
  }
}

void AdeoMcu::parse_buffer_() {
  uint8_t consumed = 0;
  while (this->rx_count_ - consumed >= FRAME_HEADER_SIZE + 1) {
    const uint8_t *frame = this->rx_buffer_ + consumed;
    if (frame[0] != FRAME_START) {
      consumed++;
      continue;
    }
    uint32_t length = static_cast<uint32_t>(frame[4]) | (static_cast<uint32_t>(frame[5]) << 8) |
                      (static_cast<uint32_t>(frame[6]) << 16) | (static_cast<uint32_t>(frame[7]) << 24);
    if (length > FRAME_MAX_PAYLOAD) {
      // Implausible length: treat the start byte as spurious and resynchronise.
      consumed++;
      continue;
    }
    uint8_t total = FRAME_HEADER_SIZE + length + 1;
    if (consumed + total > this->rx_count_)
      break;  // Frame not fully received yet; wait for more bytes.
    uint16_t type = static_cast<uint16_t>(frame[2]) | (static_cast<uint16_t>(frame[3]) << 8);
    if (frame[FRAME_HEADER_SIZE + length] == crc8_(frame, FRAME_HEADER_SIZE + length)) {
      this->handle_frame_(type, frame + FRAME_HEADER_SIZE, length);
    } else {
      ESP_LOGW(TAG, "Bad CRC for frame type 0x%04X", type);
    }
    consumed += total;
  }
  if (consumed > 0) {
    this->rx_count_ -= consumed;
    memmove(this->rx_buffer_, this->rx_buffer_ + consumed, this->rx_count_);
  }
}

void AdeoMcu::handle_frame_(uint16_t type, const uint8_t *payload, uint32_t length) {
  // Every mapped frame carries the channel byte followed by at least one value byte.
  if (length < 2) {
    ESP_LOGD(TAG, "Ignoring short frame type 0x%04X", type);
    return;
  }
  switch (type) {
    case FRAME_LIGHT_POWER:
      this->light_power_ = payload[1] != 0;
      this->light_callback_.call(this->light_power_, this->light_brightness_, this->light_color_temperature_kelvin_);
      break;
    case FRAME_LIGHT_BRIGHTNESS:
      this->light_brightness_ = payload[1];
      this->light_callback_.call(this->light_power_, this->light_brightness_, this->light_color_temperature_kelvin_);
      break;
    case FRAME_LIGHT_COLOR_TEMPERATURE:
      if (length < 5)
        break;
      this->light_color_temperature_kelvin_ =
          static_cast<uint32_t>(payload[1]) | (static_cast<uint32_t>(payload[2]) << 8) |
          (static_cast<uint32_t>(payload[3]) << 16) | (static_cast<uint32_t>(payload[4]) << 24);
      this->light_callback_.call(this->light_power_, this->light_brightness_, this->light_color_temperature_kelvin_);
      break;
    case FRAME_FAN_POWER:
      this->fan_power_ = payload[1] == FAN_POWER_ON;
      this->fan_callback_.call(this->fan_power_, this->fan_speed_percent_, this->fan_breeze_, this->fan_reverse_);
      break;
    case FRAME_FAN_SPEED:
      this->fan_speed_percent_ = payload[1];
      this->fan_callback_.call(this->fan_power_, this->fan_speed_percent_, this->fan_breeze_, this->fan_reverse_);
      break;
    case FRAME_FAN_BREEZE:
      this->fan_breeze_ = payload[1] == FAN_BREEZE_ON;
      this->fan_callback_.call(this->fan_power_, this->fan_speed_percent_, this->fan_breeze_, this->fan_reverse_);
      break;
    case FRAME_FAN_DIRECTION:
      this->fan_reverse_ = payload[1] != 0;
      this->fan_callback_.call(this->fan_power_, this->fan_speed_percent_, this->fan_breeze_, this->fan_reverse_);
      break;
    default:
      ESP_LOGD(TAG, "Unhandled frame type 0x%04X", type);
      break;
  }
}

void AdeoMcu::write_light(bool state, uint8_t brightness, uint32_t color_temperature_kelvin) {
  if (state != this->light_power_) {
    const uint8_t payload[2] = {CHANNEL_LIGHT, static_cast<uint8_t>(state ? 1 : 0)};
    this->send_frame_(FRAME_LIGHT_POWER, payload, sizeof(payload));
    this->light_power_ = state;
    ESP_LOGD(TAG, "Light power -> %s", ONOFF(state));
  }
  if (brightness != this->light_brightness_) {
    const uint8_t payload[2] = {CHANNEL_LIGHT, brightness};
    this->send_frame_(FRAME_LIGHT_BRIGHTNESS, payload, sizeof(payload));
    this->light_brightness_ = brightness;
    ESP_LOGD(TAG, "Light brightness -> %u%%", brightness);
  }
  if (color_temperature_kelvin != this->light_color_temperature_kelvin_) {
    const uint8_t payload[5] = {CHANNEL_LIGHT, static_cast<uint8_t>(color_temperature_kelvin),
                                static_cast<uint8_t>(color_temperature_kelvin >> 8),
                                static_cast<uint8_t>(color_temperature_kelvin >> 16),
                                static_cast<uint8_t>(color_temperature_kelvin >> 24)};
    this->send_frame_(FRAME_LIGHT_COLOR_TEMPERATURE, payload, sizeof(payload));
    this->light_color_temperature_kelvin_ = color_temperature_kelvin;
    ESP_LOGD(TAG, "Light color temperature -> %u K", static_cast<unsigned>(color_temperature_kelvin));
  }
}

void AdeoMcu::write_fan(bool state, uint8_t speed_percent, bool breeze, bool reverse) {
  if (state != this->fan_power_) {
    const uint8_t payload[2] = {CHANNEL_FAN, static_cast<uint8_t>(state ? FAN_POWER_ON : 0)};
    this->send_frame_(FRAME_FAN_POWER, payload, sizeof(payload));
    this->fan_power_ = state;
    ESP_LOGD(TAG, "Fan power -> %s", ONOFF(state));
  }
  if (speed_percent != this->fan_speed_percent_) {
    const uint8_t payload[2] = {CHANNEL_FAN, speed_percent};
    this->send_frame_(FRAME_FAN_SPEED, payload, sizeof(payload));
    this->fan_speed_percent_ = speed_percent;
    ESP_LOGD(TAG, "Fan speed -> %u%%", speed_percent);
  }
  if (breeze != this->fan_breeze_) {
    const uint8_t payload[2] = {CHANNEL_FAN, static_cast<uint8_t>(breeze ? FAN_BREEZE_ON : 0)};
    this->send_frame_(FRAME_FAN_BREEZE, payload, sizeof(payload));
    this->fan_breeze_ = breeze;
    ESP_LOGD(TAG, "Fan breeze -> %s", ONOFF(breeze));
  }
  if (reverse != this->fan_reverse_) {
    const uint8_t payload[2] = {CHANNEL_FAN, static_cast<uint8_t>(reverse ? 1 : 0)};
    this->send_frame_(FRAME_FAN_DIRECTION, payload, sizeof(payload));
    this->fan_reverse_ = reverse;
    ESP_LOGD(TAG, "Fan direction -> %s", reverse ? "reverse" : "forward");
  }
}

void AdeoMcu::send_frame_(uint16_t type, const uint8_t *payload, uint8_t length) {
  uint8_t frame[FRAME_HEADER_SIZE + FRAME_MAX_PAYLOAD + 1];
  frame[0] = FRAME_START;
  frame[1] = 0x00;
  frame[2] = static_cast<uint8_t>(type & 0xFF);
  frame[3] = static_cast<uint8_t>(type >> 8);
  frame[4] = length;  // Payloads are always < 256 bytes, so the upper length bytes stay zero.
  frame[5] = 0;
  frame[6] = 0;
  frame[7] = 0;
  for (uint8_t i = 0; i < length; i++)
    frame[FRAME_HEADER_SIZE + i] = payload[i];
  uint8_t total = FRAME_HEADER_SIZE + length;
  frame[total] = crc8_(frame, total);
  this->write_array(frame, total + 1);
}

uint8_t AdeoMcu::crc8_(const uint8_t *data, size_t length) {
  // CRC-8 with polynomial 0x07, initial value 0x00 (no reflection, no final XOR).
  uint8_t crc = 0;
  for (size_t i = 0; i < length; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x07) : static_cast<uint8_t>(crc << 1);
  }
  return crc;
}

void AdeoMcu::dump_config() {
  ESP_LOGCONFIG(TAG, "Adeo MCU:");
  this->check_uart_settings(115200);
}

}  // namespace adeo_mcu
}  // namespace esphome
