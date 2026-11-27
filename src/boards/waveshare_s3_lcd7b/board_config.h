#pragma once

#include <stdint.h>

// Waveshare ESP32-S3-Touch-LCD-7B: ESP32-S3 with 16 MB flash and 8 MB octal
// PSRAM, a 7 inch 1024x600 panel on a 16 bit RGB bus, GT911 touch, and a
// CH32V003 I/O expander for power rails, resets, SD CS, USB/CAN mux, and
// PWM backlight control.
//
// The UI is drawn natively at 1024x600 so text, borders and graphics fill
// the glass at full resolution without software upscaling. See panel.cpp.

#define BOARD_ID "waveshare-s3-lcd7b"
#define BOARD_MODEL "Waveshare-ESP32-S3-Touch-LCD-7B"

// Its own image and its own entry in version.json. An image for another
// board would start on this one and find nothing where it expects it.
#define BOARD_OTA_ASSET "SpoolmanScale-" BOARD_ID ".bin"
#define BOARD_VERSION_NODE BOARD_ID

// The CH32V003 provides hardware PWM backlight dimming on register 0x05.
// The UI renders 1:1 at 1024x600, so no block alignment is required.
#define BOARD_BACKLIGHT_PWM 1
#define BOARD_PANEL_ALIGN_X 1
#define BOARD_PANEL_ALIGN_Y 1

// Native UI and panel resolution (1024x600).
#define BOARD_DISPLAY_W 1024
#define BOARD_DISPLAY_H 600
#define BOARD_NATIVE_W 1024
#define BOARD_NATIVE_H 600

// 8 MB of octal PSRAM, so list rows and LVGL objects live there instead of
// internal RAM. At 1024x600 the two 10-line RGB bounce buffers take 40 KB of
// internal DMA RAM (leaving ~149 KB before LVGL and WiFi); putting LVGL in
// octal PSRAM from boot avoids pinning ~30 KB of buildUI() objects in internal
// RAM before WiFi connects, keeping idle internal heap well above the 60 KB
// background-job reserve. Keep the LVGL draw buffer at 12 lines (24.5 KB) in
// PSRAM so it fits inside the 32 KB data cache.
#define BOARD_LIST_ROWS_IN_PSRAM 1
#define LVGL_MEM_INTERNAL_BUDGET 0
#define BOARD_DRAW_BUF_LINES 12
#define BOARD_DRAW_BUF_INTERNAL 0

// The board's own I2C bus and the CH32V003 expander, before the SD card
// (whose chip select is an expander pin) and the display (whose power, reset,
// and backlight are).
void boardEarlyInit();

namespace hw_pins {

// The external sensor bus, PN532 and NAU7802, on the UART2 connector.
//
// Not the board's I2C connector, although it is right there: that bus carries
// the CH32V003 I/O expander at address 0x24 - the PN532's own address. Putting
// the PN532 on the board's I2C bus would collide with the expander on every
// frame.
//
// GPIO43 and GPIO44 are UART0, which the board routes either to the USB to
// UART chip or to the UART2 connector via the UART1/UART2 switch. With the
// switch on UART2 the two pins are free for I2C_EXT, and the firmware logs
// over the native USB connector instead. With the switch on UART1 the UART
// bridge drives GPIO44 and the sensor bus does not work.
constexpr int8_t I2C_EXT_SDA = 43; // UART2 connector, TX
constexpr int8_t I2C_EXT_SCL = 44; // UART2 connector, RX

// Optional PN532 reset line on the 3-pin GPIO connector (3V3, GND, GP6).
// Left unconnected, driving it does nothing.
constexpr int8_t PN532_RESET_WIRE = 6;
constexpr int8_t PN532_RESET_SAFE = 6;

// The library calls pinMode(INPUT) on this pin and never reads it. GPIO16 is
// the input from the RS485 transceiver, an input already.
constexpr int8_t PN532_IRQ_UNUSED = 16;

// The board's own bus: GT911 touch, CH32V003 expander, the I2C connector.
constexpr int8_t BOARD_SDA = 8;
constexpr int8_t BOARD_SCL = 9;
constexpr int8_t TOUCH_INT = 4;

// The card's chip select is an expander pin (EXIO4), which the SD library
// cannot drive directly: boardEarlyInit() holds EXIO4 low to select the card
// for good, it is alone on its SPI bus, and the library toggles GPIO15
// (RS485 TXD) harmlessly as its dummy CS pin.
constexpr int8_t SD_CS = 15;
constexpr int8_t SD_SCK = 12;
constexpr int8_t SD_MOSI = 11;
constexpr int8_t SD_MISO = 13;

// The 16-bit RGB565 bus (B3..B7, G2..G7, R3..R7).
constexpr int8_t LCD_PCLK = 7;
constexpr int8_t LCD_HSYNC = 46;
constexpr int8_t LCD_VSYNC = 3;
constexpr int8_t LCD_DE = 5;
constexpr int8_t LCD_DATA[16] = {
    14, 38, 18, 17, 10,     // B3..B7
    39, 0,  45, 48, 47, 21, // G2..G7
    1,  2,  42, 41, 40,     // R3..R7
};

// CH32V003 EXIO outputs, by bit.
constexpr uint8_t EXIO_TOUCH_RST = 1;
constexpr uint8_t EXIO_BACKLIGHT = 2;
constexpr uint8_t EXIO_LCD_RST = 3;
constexpr uint8_t EXIO_SD_CS = 4;   // low selects the card
constexpr uint8_t EXIO_USB_SEL = 5; // low: GPIO19/20 are USB, high: CAN
constexpr uint8_t EXIO_LCD_VDD = 6; // high enables LCD power rail

} // namespace hw_pins
