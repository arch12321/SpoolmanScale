#pragma once

#include <Wire.h>
#include <stdint.h>

// CH32V003 smart I/O expander on the Waveshare ESP32-S3-Touch-LCD-7B.
//
// Communicates at I2C address 0x24 with register-addressed transfers:
//   0x02  pin direction/mode (0xFF = outputs)
//   0x03  digital output bitmask (EXIO0..EXIO7)
//   0x05  backlight PWM register (inverted: 0 = brightest, 255 = off)
namespace ch32v003 {

bool begin(TwoWire& wire, uint8_t initial_levels);
bool write(uint8_t pin, bool level);
bool setPwm(uint8_t raw_duty);

}
