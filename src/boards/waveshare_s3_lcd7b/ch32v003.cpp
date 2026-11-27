#include "ch32v003.h"

namespace ch32v003 {

static constexpr uint8_t I2C_ADDR    = 0x24;
static constexpr uint8_t REG_MODE    = 0x02;
static constexpr uint8_t REG_OUTPUTS = 0x03;
static constexpr uint8_t REG_PWM     = 0x05;

static constexpr uint8_t MODE_ALL_OUTPUT = 0xFF;

static TwoWire* s_wire   = nullptr;
static uint8_t  s_levels = 0;

static bool writeReg(uint8_t reg, uint8_t value) {
  if (!s_wire) return false;
  s_wire->beginTransmission(I2C_ADDR);
  s_wire->write(reg);
  s_wire->write(value);
  return s_wire->endTransmission() == 0;
}

bool begin(TwoWire& wire, uint8_t initial_levels) {
  s_wire   = &wire;
  s_levels = initial_levels;
  const bool out_pre_ok = writeReg(REG_OUTPUTS, s_levels);
  const bool mode_ok    = writeReg(REG_MODE, MODE_ALL_OUTPUT);
  const bool out_ok     = writeReg(REG_OUTPUTS, s_levels);
  const bool pwm_ok     = writeReg(REG_PWM, 255);
  return out_pre_ok && mode_ok && out_ok && pwm_ok;
}

bool write(uint8_t pin, bool level) {
  if (level) s_levels |= (uint8_t)(1u << pin);
  else       s_levels &= (uint8_t)~(1u << pin);
  return writeReg(REG_OUTPUTS, s_levels);
}

bool setPwm(uint8_t raw_duty) {
  return writeReg(REG_PWM, raw_duty);
}

}
