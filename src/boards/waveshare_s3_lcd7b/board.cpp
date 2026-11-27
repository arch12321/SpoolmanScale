#include "boards/board.h"

#include <Arduino.h>
#include <Wire.h>

#include "ch32v003.h"
#include "hardware/sd_logger.h"

// Initial expander state at boot: touch and LCD held in reset, backlight off,
// LCD power rail off until panelBegin(), SD card selected (EXIO4 low), and
// GPIO19/20 routed to native USB (EXIO5 low).
static constexpr uint8_t EXIO_AT_BOOT = 0x00;
static constexpr uint32_t BOARD_I2C_HZ = 400000;

void boardEarlyInit() {
  Wire.begin(hw_pins::BOARD_SDA, hw_pins::BOARD_SCL, BOARD_I2C_HZ);
  if (ch32v003::begin(Wire, EXIO_AT_BOOT)) {
    Serial.println("Board: CH32V003 expander ready");
    logSD("Board: CH32V003 expander ready");
  } else {
    Serial.println("Board: CH32V003 expander does not answer on the board I2C bus");
    logSD("Board: CH32V003 expander does not answer on the board I2C bus");
  }
}
