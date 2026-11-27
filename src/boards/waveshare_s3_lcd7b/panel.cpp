#include "hardware/panel.h"

#include "app_config.h"
#include "boards/board.h"
#include "hardware/display.h"
#include "hardware/sd_logger.h"

#include <Arduino.h>
#include <Wire.h>
#include <driver/rtc_io.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <string.h>

#include "ch32v003.h"
#include "gt911.h"

// ============================================================
//  1024x600 NATIVE GLASS FOR A 1024x600 UI
//
//  The panel has no memory of its own: the ESP32 clocks every pixel out of a
//  frame buffer in PSRAM. LVGL draws natively at 1024x600, so panelWrite()
//  copies each strip 1:1 into that frame buffer.
// ============================================================

static constexpr int PANEL_W = 1024;
static constexpr int PANEL_H = 600;
static_assert(BOARD_PANEL_ALIGN_X == 1 && BOARD_PANEL_ALIGN_Y == 1,
              "native 1024x600 panel needs no block alignment");
static_assert(DISPLAY_W_PX == PANEL_W && DISPLAY_H_PX == PANEL_H,
              "UI resolution does not match the 1024x600 panel");

// Max-refresh ST7262 1024x600 timings on 80 MHz octal PSRAM + XIP-from-PSRAM:
// 1194 x 619 clocks per frame at 18 MHz (~17.78 MHz actual from 160 MHz / 9)
// gives ~24.0 Hz and a ~671 us 10-line bounce refill window, sitting right at
// the ~670 us octal PSRAM copy ceiling.
static constexpr uint32_t LCD_PCLK_HZ = 18000000;
static constexpr uint32_t LCD_HSYNC_PULSE = 20;
static constexpr uint32_t LCD_HSYNC_BACK = 70;
static constexpr uint32_t LCD_HSYNC_FRONT = 80;
static constexpr uint32_t LCD_VSYNC_PULSE = 3;
static constexpr uint32_t LCD_VSYNC_BACK = 8;
static constexpr uint32_t LCD_VSYNC_FRONT = 8;

static constexpr size_t LCD_BOUNCE_LINES = 10;
static constexpr size_t LCD_DMA_BURST_BYTES = 64;

// CH32V003 register 0x05 is inverted (0 = brightest). Waveshare caps the duty
// at 97% (~247/255) so the backlight boost circuit never stalls when dimmed;
// full off uses EXIO_BACKLIGHT = 0.
static constexpr uint8_t PWM_INV_MAX_DIM = 247;

static esp_lcd_panel_handle_t s_panel = nullptr;
static uint16_t *s_fb = nullptr;
static bool s_touch_ok = false;
static_assert(BOARD_NATIVE_W == PANEL_W && BOARD_NATIVE_H == PANEL_H,
              "BOARD_NATIVE_W and _H are not the panel's size");

static void panelStop() {
  ch32v003::write(hw_pins::EXIO_BACKLIGHT, false);
  ch32v003::setPwm(255);
  if (!s_panel)
    return;
  s_fb = nullptr;
  esp_lcd_panel_del(s_panel);
  s_panel = nullptr;
}

static bool rgbBegin() {
  esp_lcd_rgb_panel_config_t cfg = {};
  cfg.clk_src = LCD_CLK_SRC_DEFAULT;
  cfg.timings.pclk_hz = LCD_PCLK_HZ;
  cfg.timings.h_res = PANEL_W;
  cfg.timings.v_res = PANEL_H;
  cfg.timings.hsync_pulse_width = LCD_HSYNC_PULSE;
  cfg.timings.hsync_back_porch = LCD_HSYNC_BACK;
  cfg.timings.hsync_front_porch = LCD_HSYNC_FRONT;
  cfg.timings.vsync_pulse_width = LCD_VSYNC_PULSE;
  cfg.timings.vsync_back_porch = LCD_VSYNC_BACK;
  cfg.timings.vsync_front_porch = LCD_VSYNC_FRONT;
  cfg.timings.flags.pclk_active_neg = 1;
  cfg.data_width = 16;
  cfg.bits_per_pixel = 16;
  cfg.num_fbs = 1;
  cfg.bounce_buffer_size_px = PANEL_W * LCD_BOUNCE_LINES;
  cfg.dma_burst_size = LCD_DMA_BURST_BYTES;
  cfg.hsync_gpio_num = hw_pins::LCD_HSYNC;
  cfg.vsync_gpio_num = hw_pins::LCD_VSYNC;
  cfg.de_gpio_num = hw_pins::LCD_DE;
  cfg.pclk_gpio_num = hw_pins::LCD_PCLK;
  cfg.disp_gpio_num = -1;
  for (int i = 0; i < 16; i++)
    cfg.data_gpio_nums[i] = hw_pins::LCD_DATA[i];
  cfg.flags.fb_in_psram = 1;

  esp_err_t err = esp_lcd_new_rgb_panel(&cfg, &s_panel);
  if (err == ESP_OK)
    err = esp_lcd_panel_reset(s_panel);
  if (err == ESP_OK)
    err = esp_lcd_panel_init(s_panel);
  if (err != ESP_OK) {
    Serial.printf("Panel: the RGB driver refused, error 0x%x\n", (unsigned)err);
    return false;
  }
  void *fb = nullptr;
  if (esp_lcd_rgb_panel_get_frame_buffer(s_panel, 1, &fb) != ESP_OK || !fb) {
    Serial.println("Panel: no frame buffer");
    return false;
  }
  s_fb = (uint16_t *)fb;
  memset(s_fb, 0, (size_t)PANEL_W * PANEL_H * sizeof(uint16_t));
  esp_register_shutdown_handler(panelStop);
  return true;
}

static void touchBegin() {
  static constexpr uint32_t RESET_HOLD_MS = 10;
  static constexpr uint32_t ADDR_HOLD_MS = 10;
  static constexpr uint32_t BOOT_MS = 60;
  pinMode(hw_pins::TOUCH_INT, OUTPUT);
  digitalWrite(hw_pins::TOUCH_INT, LOW);
  ch32v003::write(hw_pins::EXIO_TOUCH_RST, false);
  delay(RESET_HOLD_MS);
  ch32v003::write(hw_pins::EXIO_TOUCH_RST, true);
  delay(ADDR_HOLD_MS);
  pinMode(hw_pins::TOUCH_INT, INPUT);
  delay(BOOT_MS);
  s_touch_ok = gt911::begin(Wire);
  if (s_touch_ok) {
    Serial.printf("Touch: GT911 ready, reports %u x %u\n",
                  (unsigned)gt911::maxX(), (unsigned)gt911::maxY());
    logSDf("Touch: GT911 ready, reports %u x %u (panel driven at %d x %d)",
           (unsigned)gt911::maxX(), (unsigned)gt911::maxY(), PANEL_W, PANEL_H);
  } else {
    Serial.println("Touch: GT911 does not answer");
    logSD("Touch: GT911 does not answer");
  }
}

bool panelBegin() {
  static constexpr uint32_t LCD_POWER_SETTLE_MS = 20;
  static constexpr uint32_t LCD_RESET_SETTLE_MS = 20;
  // Enable LCD power rail first, then release LCD reset.
  ch32v003::write(hw_pins::EXIO_LCD_VDD, true);
  delay(LCD_POWER_SETTLE_MS);
  ch32v003::write(hw_pins::EXIO_LCD_RST, true);
  delay(LCD_RESET_SETTLE_MS);

  const bool lcd_ok = rgbBegin();
  if (!lcd_ok)
    logSD("Panel: the RGB driver did not start, see the serial log");
  logSDf("Panel: %d x %d at %u MHz, %u bounce lines, internal heap %u free",
         PANEL_W, PANEL_H, (unsigned)(LCD_PCLK_HZ / 1000000),
         (unsigned)LCD_BOUNCE_LINES,
         (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  touchBegin();
  if (lcd_ok)
    panelBacklightOn(BRIGHT_NORMAL_DEFAULT);
  return lcd_ok;
}

void panelWrite(int32_t x, int32_t y, int32_t w, int32_t h,
                const uint16_t *px) {
  if (!s_fb)
    return;
  if (x == 0 && w == PANEL_W) {
    memcpy(s_fb + y * PANEL_W, px, (size_t)w * (size_t)h * sizeof(uint16_t));
    return;
  }
  for (int32_t row = 0; row < h; row++) {
    memcpy(s_fb + (y + row) * PANEL_W + x, px + row * w,
           (size_t)w * sizeof(uint16_t));
  }
}

static int16_t clampTo(int32_t v, int32_t max) {
  if (v < 0)
    return 0;
  if (v > max)
    return (int16_t)max;
  return (int16_t)v;
}

uint8_t panelTouchRead(PanelTouchPoint *points, uint8_t max_points) {
  static constexpr uint8_t READ_MAX = 5;
  if (!s_touch_ok)
    return 0;
  gt911::Point raw[READ_MAX];
  if (max_points > READ_MAX)
    max_points = READ_MAX;
  const uint8_t n = gt911::read(raw, max_points);
  const int32_t chip_w = gt911::maxX() ? gt911::maxX() : PANEL_W;
  const int32_t chip_h = gt911::maxY() ? gt911::maxY() : PANEL_H;
  for (uint8_t i = 0; i < n; i++) {
    points[i].x = clampTo((int32_t)raw[i].x * PANEL_W / chip_w, PANEL_W - 1);
    points[i].y = clampTo((int32_t)raw[i].y * PANEL_H / chip_h, PANEL_H - 1);
  }
  return n;
}

void panelSetNative(bool on) { (void)on; }

const uint16_t *panelGlass() { return s_fb; }

void panelSetBrightness(uint8_t brightness) {
  uint8_t inv = (uint8_t)(255 - brightness);
  if (inv > PWM_INV_MAX_DIM)
    inv = PWM_INV_MAX_DIM;
  ch32v003::setPwm(inv);
}

void panelBacklightOff() {
  ch32v003::write(hw_pins::EXIO_BACKLIGHT, false);
  ch32v003::setPwm(255);
}

void panelBacklightOn(uint8_t brightness) {
  ch32v003::write(hw_pins::EXIO_BACKLIGHT, true);
  panelSetBrightness(brightness);
}

void panelPrepareDeepSleep() {
  panelBacklightOff();
  if (s_touch_ok)
    gt911::clearStatus();
  const gpio_num_t pin = (gpio_num_t)hw_pins::TOUCH_INT;
  const bool idle_high = s_touch_ok && gt911::intIdleHigh();
  const int wake_level = idle_high ? 0 : 1;
  rtc_gpio_init(pin);
  rtc_gpio_set_direction(pin, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pulldown_dis(pin);
  rtc_gpio_pullup_en(pin);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
  int level = 0;
  for (int i = 0; i < 20; i++) {
    delay(10);
    level = gpio_get_level(pin);
    if (level != wake_level)
      break;
  }
  logSDf("Deep sleep: INT %d, touch %s, idle %s, wake on %d", level,
         s_touch_ok ? "ok" : "not ready", idle_high ? "high" : "low",
         wake_level);
  if (!s_touch_ok || level == wake_level) {
    logSD("Deep sleep: touch wake not armed");
    return;
  }
  esp_sleep_enable_ext0_wakeup(pin, wake_level);
}
