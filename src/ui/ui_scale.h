#pragma once

#if defined(ARDUINO)
#include "hardware/display.h"
#elif defined(BOARD_WT32_SC01_PLUS) || defined(BOARD_WAVESHARE_S3_LCD7) ||     \
    defined(BOARD_WAVESHARE_S3_LCD7B) || defined(BOARD_GUITION_JC3248W535C)
#include "boards/board.h"
#endif

// Base UI layout coordinates were designed for 480x320. On boards whose
// panel runs natively at a higher resolution (e.g. Waveshare 7B at 1024x600),
// coordinates, sizes and font sizes scale proportionally to the native glass.
static constexpr int UI_BASE_W = 480;
static constexpr int UI_BASE_H = 320;

#ifdef BOARD_DISPLAY_W
static constexpr int UI_PANEL_W = BOARD_DISPLAY_W;
static constexpr int UI_PANEL_H = BOARD_DISPLAY_H;
#else
static constexpr int UI_PANEL_W = UI_BASE_W;
static constexpr int UI_PANEL_H = UI_BASE_H;
#endif

static constexpr int uiScaleX(int v) {
  return (UI_PANEL_W == UI_BASE_W)
             ? v
             : (v >= 0 ? (v * UI_PANEL_W + UI_BASE_W / 2) / UI_BASE_W
                       : -((-v * UI_PANEL_W + UI_BASE_W / 2) / UI_BASE_W));
}

static constexpr int uiScaleY(int v) {
  return (UI_PANEL_H == UI_BASE_H)
             ? v
             : (v >= 0 ? (v * UI_PANEL_H + UI_BASE_H / 2) / UI_BASE_H
                       : -((-v * UI_PANEL_H + UI_BASE_H / 2) / UI_BASE_H));
}

// Uniform scale based on vertical ratio so circles, swatches, radii and icons
// stay square and fit inside row heights.
static constexpr int uiScaleS(int v) { return uiScaleY(v); }

#define UI_SX(v) uiScaleX(v)
#define UI_SY(v) uiScaleY(v)
#define UI_SS(v) uiScaleS(v)

#if defined(BOARD_DISPLAY_H) && BOARD_DISPLAY_H >= 600
#define UI_IS_HD 1
#define UI_HD(hd, base) (hd)
// Native 7" 1024x600 workbench typography: ~1.35x-1.5x over 3.5" 480x320 using
// exact 1:1 pre-rasterized LVGL bitmap fonts. Localized text sizes (12..24)
// stay within the fr_supp_* range; icons (36) and big readouts (44) use native
// high-res glyphs cleanly.
#define UI_FONT_8 (&lv_font_montserrat_ext_12)
#define UI_FONT_10 (&lv_font_montserrat_ext_14)
#define UI_FONT_12 (&lv_font_montserrat_ext_16)
#define UI_FONT_14 (&lv_font_montserrat_ext_18)
#define UI_FONT_16 (&lv_font_montserrat_ext_20)
#define UI_FONT_18 (&lv_font_montserrat_ext_24)
#define UI_FONT_20 (&lv_font_montserrat_ext_24)
#define UI_FONT_22 (&lv_font_montserrat_ext_28)
#define UI_FONT_24 (&lv_font_montserrat_ext_36)
#define UI_FONT_28 (&lv_font_montserrat_ext_44)
#else
#define UI_IS_HD 0
#define UI_HD(hd, base) (base)
#define UI_FONT_8 (&lv_font_montserrat_ext_8)
#define UI_FONT_10 (&lv_font_montserrat_ext_10)
#define UI_FONT_12 (&lv_font_montserrat_ext_12)
#define UI_FONT_14 (&lv_font_montserrat_ext_14)
#define UI_FONT_16 (&lv_font_montserrat_ext_16)
#define UI_FONT_18 (&lv_font_montserrat_ext_18)
#define UI_FONT_20 (&lv_font_montserrat_ext_20)
#define UI_FONT_22 (&lv_font_montserrat_ext_22)
#define UI_FONT_24 (&lv_font_montserrat_ext_24)
#define UI_FONT_28 (&lv_font_montserrat_ext_28)
#endif
