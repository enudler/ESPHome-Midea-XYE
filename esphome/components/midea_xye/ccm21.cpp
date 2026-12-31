#ifdef USE_ARDUINO
#include "climate_midea_xye.h"
#include "xye_adapter.h"
#include "esphome/core/hal.h"

namespace esphome::midea::xye {

static constexpr uint8_t STATUS = 0xd0;
static constexpr uint32_t STALE_MS = 15000;

// D0 doesn't expose a verified compressor bit. Estimate demand only while
// the indoor fan is moving (byte 13 ramps up even in fan-only mode).
static ClimateAction ccm21_action(ClimateMode selected, uint8_t airflow, float room, float target) {
  if (selected == ClimateMode::CLIMATE_MODE_OFF) return ClimateAction::CLIMATE_ACTION_OFF;
  if (!(airflow & 0xf0) || airflow == 0xff) return ClimateAction::CLIMATE_ACTION_IDLE;
  switch (selected) {
    case ClimateMode::CLIMATE_MODE_COOL:
      if (room > target) return ClimateAction::CLIMATE_ACTION_COOLING;
      break;
    case ClimateMode::CLIMATE_MODE_HEAT:
      if (room < target) return ClimateAction::CLIMATE_ACTION_HEATING;
      break;
    case ClimateMode::CLIMATE_MODE_DRY: return ClimateAction::CLIMATE_ACTION_DRYING;
    case ClimateMode::CLIMATE_MODE_FAN_ONLY: return ClimateAction::CLIMATE_ACTION_FAN;
    default: break;
  }
  return ClimateAction::CLIMATE_ACTION_IDLE;
}

void ClimateMideaXYE::ccm21_control_(const ClimateCall &call) {
  if (!last_status_ || millis() - last_status_ > STALE_MS) {
    ESP_LOGW("ccm21", "Unit %u: no fresh status, ignoring command", address_);
    return;
  }
  // Merge calls until our next slot. Don't publish requested values as actual state.
  if (!pending_ && (!last_write_ || millis() - last_write_ > 6000)) {
    desired_mode_ = mode;
    desired_fan_ = fan_mode.value_or(ClimateFanMode::CLIMATE_FAN_AUTO);
    desired_target_ = target_temperature;
  }
  if (call.get_mode().has_value()) desired_mode_ = *call.get_mode();
  if (call.get_fan_mode().has_value()) desired_fan_ = *call.get_fan_mode();
  if (call.get_target_temperature().has_value()) desired_target_ = *call.get_target_temperature();
  pending_ = desired_target_ >= 16 && desired_target_ <= 30;
}

void ClimateMideaXYE::ccm21_update_() {
  // Multiple addresses on one UART require staggered slots longer than response_timeout.
  uint8_t discard;
  while (uart_->available() && uart_->read_byte(&discard)) {}
  if (last_status_ && millis() - last_status_ > STALE_MS) {
    last_status_ = 0;
    pending_ = false;
    current_temperature = target_temperature = NAN;
    action = ClimateAction::CLIMATE_ACTION_IDLE;
    status_set_warning();
    publish_state();
  }
  const bool write = pending_;
  TransmitData frame(write ? Command::SET : static_cast<Command>(STATUS), address_);
  frame.raw[4] = 0x80;
  if (write) {
    auto &d = frame.message.data.standard;
    d.operation_mode = XYEAdapter::get_operation_mode(desired_mode_);
    d.fan_mode = XYEAdapter::get_fan_mode(desired_fan_);
    d.target_temperature.value = static_cast<uint8_t>(roundf(desired_target_));
    pending_ = false;
    last_write_ = millis();
  }
  frame.update_crc();
  uint8_t wire[1 + TX_MESSAGE_LENGTH] = {0xfe};
  memcpy(wire + 1, frame.raw, TX_MESSAGE_LENGTH);
  uart_->write_array(wire, sizeof(wire));
  // A C3 acknowledgement can still contain the old state. Only trust a fresh D0.
  if (!write) set_timeout("ccm21-read", response_timeout, [this]() { ccm21_read_(); });
}

void ClimateMideaXYE::ccm21_read_() {
  uint8_t buf[96];
  size_t n = 0;
  while (n < sizeof(buf) && uart_->available() && uart_->read_byte(&buf[n])) ++n;
  for (size_t i = 0; i + 32 <= n; ++i) {
    const auto *r = buf + i;
    if (r[0] != 0xaa || r[1] != STATUS || r[2] != 0x80 || r[3] || r[4] != address_ || r[5] || r[31] != 0x55)
      continue;
    uint8_t sum = 0;
    for (unsigned j = 0; j < 32; ++j) sum += r[j];
    if (sum != 0xff || r[8] < 16 || r[8] > 30) continue;

    ++valid_polls_;
    // Byte 21 retains the last selection even when powered down.
    // Ignore transitional snapshots where power and mode have not caught up.
    if (bool(r[6]) != bool(r[21] & 0x80)) return;
    const auto actual = !r[6] ? ClimateMode::CLIMATE_MODE_OFF :
        XYEAdapter::get_climate_mode(static_cast<OperationMode>(r[21]));
    // D0 reports seven speed levels, not the bit mask sent in C3.
    auto fan = ClimateFanMode::CLIMATE_FAN_AUTO;
    if (!(r[7] & 0x80)) {
      if (r[7] == 0) fan = fan_mode.value_or(ClimateFanMode::CLIMATE_FAN_AUTO);
      else if (r[7] <= 2) fan = ClimateFanMode::CLIMATE_FAN_LOW;
      else if (r[7] <= 5) fan = ClimateFanMode::CLIMATE_FAN_MEDIUM;
      else fan = ClimateFanMode::CLIMATE_FAN_HIGH;
    }
    const float room = (int(r[9]) - 50) * 0.5f;
    const auto activity = ccm21_action(actual, r[13], room, r[8]);
    const bool changed = action != activity || !last_status_ || mode != actual || fan_mode != fan ||
                         target_temperature != r[8] || current_temperature != room;
    last_status_ = millis();
    status_clear_warning();
    if (changed) {
      action = activity;
      mode = actual;
      fan_mode = fan;
      target_temperature = r[8];
      current_temperature = room;
      ESP_LOGI("ccm21", "Unit %u: state=%02X selection=%02X fan=%02X target=%u room=%.1f",
               address_, r[6], r[21], r[7], r[8], room);
      publish_state();
    }
    return;
  }
  ++missed_polls_;
  ESP_LOGW("ccm21", "Unit %u: missing or invalid D0 (%u bytes)", address_, unsigned(n));
}

}  // namespace esphome::midea::xye
#endif
