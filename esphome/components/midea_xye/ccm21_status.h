#pragma once
#include <cstdint>
#include "esphome/components/climate/climate.h"

namespace esphome::midea::xye::ccm21 {
using climate::ClimateAction;
using climate::ClimateMode;

// A D0 reply has its own layout. C3 acknowledgements are never status.
inline bool valid(const uint8_t *r, uint8_t address, uint8_t command) {
  if (r[0] != 0xaa || r[1] != command || r[2] != 0x80 || r[3] || r[4] != address || r[5] || r[31] != 0x55)
    return false;
  uint8_t sum = 0;
  for (unsigned j = 0; j < 32; ++j) sum += r[j];
  return sum == 0xff;
}

inline ClimateAction indicator(ClimateMode mode, ClimateAction estimate, bool use_mode) {
  if (use_mode && mode == ClimateMode::CLIMATE_MODE_COOL) return ClimateAction::CLIMATE_ACTION_COOLING;
  if (use_mode && mode == ClimateMode::CLIMATE_MODE_HEAT) return ClimateAction::CLIMATE_ACTION_HEATING;
  return estimate;
}

struct Settings {
  ClimateMode mode;
  climate::ClimateFanMode fan;
  uint8_t target;
  bool operator==(const Settings &other) const {
    return mode == other.mode && fan == other.fan && target == other.target;
  }
};

// Only repeat a SET after several fresh reports of the unchanged baseline.
// Partial changes, wall-controller overrides and silence must not trigger a replay.
struct Verification {
  enum Result { WAIT, RETRY, CONFIRMED, FAILED };
  Settings before{}, wanted{};
  uint32_t sent{0};
  uint8_t samples{0};
  bool active{false}, retried{false}, diverged{false};

  void start(Settings from, Settings to, uint32_t now) {
    *this = {from, to, now, 0, true, false, false};
  }
  Result observe(Settings current, uint32_t now) {
    if (!active) return WAIT;
    if (current == wanted) {
      active = false;
      return CONFIRMED;
    }
    diverged |= !(current == before);
    if (samples < 255) ++samples;
    if (now - sent < 12000) return WAIT;
    if (!retried && !diverged && samples >= 3 && now - sent < 15000) {
      retried = true;
      sent = now;
      return RETRY;
    }
    active = false;
    return FAILED;
  }
};
}  // namespace esphome::midea::xye::ccm21
