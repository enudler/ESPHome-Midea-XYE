// c++ -std=c++17 -Itests/native/stubs -Iesphome/components/midea_xye tests/native/test_ccm21_status.cpp
#include <cassert>
#include "ccm21_status.h"

using namespace esphome::climate;
using namespace esphome::midea::xye::ccm21;

int main() {
  uint8_t status[] = {0xaa,0xd0,0x80,0,1,0,0,0x80,0x1b,0x60,0x6b,0x69,0x14,0,0,0,
                      0x25,0,0,0xff,0x1b,4,0,0,0,0,0,0,0,0,0x89,0x55};
  uint8_t detail[] = {0xaa,0xd1,0x80,0,1,0,0x43,0x32,0,0xff,0xff,0,0,0x28,1,0xf0,
                      0,0,0,0,0,0,0,0,0,1,0,0x2e,0x17,0,0xdc,0x55};
  assert(valid(status, 1, 0xd0));
  assert(valid(detail, 1, 0xd1));
  assert(!valid(detail, 1, 0xd0));
  assert(!valid(status, 2, 0xd0));
  status[8] ^= 1;
  assert(!valid(status, 1, 0xd0));

  Settings off{CLIMATE_MODE_OFF, CLIMATE_FAN_AUTO, 24};
  Settings cool{CLIMATE_MODE_COOL, CLIMATE_FAN_AUTO, 24};
  Settings other{CLIMATE_MODE_HEAT, CLIMATE_FAN_LOW, 22};
  Verification v;
  v.start(off, cool, 0);
  assert(v.observe(off, 1500) == Verification::WAIT);
  assert(v.observe(cool, 3000) == Verification::CONFIRMED);
  assert(v.observe(off, 18000) == Verification::WAIT);
  v.start(off, cool, 0);
  v.observe(off, 3000);
  v.observe(off, 9000);
  assert(v.observe(off, 12000) == Verification::RETRY);
  assert(v.observe(off, 24000) == Verification::FAILED);
  assert(!v.active);
  v.start(off, cool, 0);
  v.observe(other, 2000);
  v.observe(off, 5000);
  assert(v.observe(off, 13000) == Verification::FAILED);
  v.start(off, cool, 0);
  assert(v.observe(off, 16000) == Verification::FAILED);
  v.start(off, cool, UINT32_MAX-9000);
  assert(v.observe(off, 1) == Verification::WAIT);
  assert(v.observe(cool, 500) == Verification::CONFIRMED);

  assert(indicator(CLIMATE_MODE_COOL, CLIMATE_ACTION_IDLE, false) == CLIMATE_ACTION_IDLE);
  assert(indicator(CLIMATE_MODE_COOL, CLIMATE_ACTION_IDLE, true) == CLIMATE_ACTION_COOLING);
  assert(indicator(CLIMATE_MODE_HEAT, CLIMATE_ACTION_IDLE, true) == CLIMATE_ACTION_HEATING);
  assert(indicator(CLIMATE_MODE_OFF, CLIMATE_ACTION_OFF, true) == CLIMATE_ACTION_OFF);
}
