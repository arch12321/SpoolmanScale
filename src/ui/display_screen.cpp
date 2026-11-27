#include "ui/display_screen.h"

#include <Arduino.h>
#include <lvgl.h>
#include <stdio.h>
#include <string.h>

#include "app/app_state.h"
#include "app/deferred_actions.h"
#include "app_config.h"
#include "hardware/display.h"
#include "hardware/display_power.h"
#include "lang.h"
#include "services/prefs_store.h"
#include "ui/navigation.h"
#include "ui/theme.h"
#include "ui/ui_common.h"

namespace {

const int DIM_OPTIONS[] = {1, 2, 5, 10, 15, 30, 0};
const int OFF_OPTIONS[] = {0, 1, 2, 5, 10, 15, 30, 60};
const int SLEEP_OPTIONS[] = {0, 5, 10, 15, 30, 60};

lv_obj_t *s_bright_val_lbl = nullptr;
lv_obj_t *s_theme_sub = nullptr;

int nextOption(const int *opts, size_t count, int cur) {
  for (size_t i = 0; i < count; i++) {
    if (opts[i] == cur)
      return opts[(i + 1) % count];
  }
  return opts[0];
}

void formatMinutesLabel(lv_obj_t *lbl, int mins) {
  if (!lbl)
    return;
  if (mins <= 0) {
    lv_label_set_text(lbl, T(STR_SCREENOFF_NEVER));
    return;
  }
  char buf[24];
  snprintf(buf, sizeof(buf), T(STR_MINUTES_FMT), mins);
  lv_label_set_text(lbl, buf);
}

void formatBrightnessPct(lv_obj_t *lbl, int raw) {
  if (!lbl)
    return;
  int pct = (raw * 100 + BRIGHT_MAX / 2) / BRIGHT_MAX;
  if (pct < 1)
    pct = 1;
  if (pct > 100)
    pct = 100;
  char buf[12];
  snprintf(buf, sizeof(buf), "%d%%", pct);
  lv_label_set_text(lbl, buf);
}

bool presetMatches(const UiThemeCustom &own, const UiThemePreset &p) {
  return own.has_accent && own.accent == p.accent && own.tone == p.tone &&
         own.strength == p.strength;
}

void styleSwatchBox(lv_obj_t *box, uint32_t col, uint32_t border_col) {
  lv_obj_set_style_bg_color(box, lv_color_hex(col), 0);
  lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(box, UI_SS(1), 0);
  lv_obj_set_style_border_color(box, lv_color_hex(border_col), 0);
  lv_obj_set_style_radius(box, UI_HD(4, UI_SS(3)), 0);
  lv_obj_set_style_pad_all(box, 0, 0);
  lv_obj_clear_flag(
      box, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
}

void addTripleSwatch(lv_obj_t *parent, int x, int y, int sz,
                     uint32_t colors[3]) {
  const int gap = UI_HD(3, UI_SS(2));
  for (int i = 0; i < 3; i++) {
    lv_obj_t *s = lv_obj_create(parent);
    lv_obj_set_size(s, sz, sz);
    lv_obj_set_pos(s, x + i * (sz + gap), y);
    styleSwatchBox(s, colors[i], UI_COL_LINE);
  }
}

void applyPaletteChoice(UiThemeId id) {
  UiThemeCustom own = uiThemeCustomStored();
  if (own.follow) {
    own.follow = false;
    uiThemeCustomStore(own);
  }
  uiThemeStore(id);
  apply_theme_live_pending = true;
}

void applyPresetChoice(int idx) {
  UiThemeCustom own = uiThemeCustomStored();
  if (idx < 0 || (size_t)idx >= uiThemePresetCount()) {
    own.has_accent = false;
    own.tone = UI_TONE_NONE;
    own.strength = UI_TONE_STRENGTH_SAME;
  } else {
    const UiThemePreset &p = uiThemePreset((size_t)idx);
    own.has_accent = true;
    own.accent = p.accent;
    own.tone = p.tone;
    own.strength = p.strength;
  }
  uiThemeCustomStore(own);
  apply_theme_live_pending = true;
}

void toggleFollowChoice() {
  UiThemeCustom own = uiThemeCustomStored();
  own.follow = !own.follow;
  uiThemeCustomStore(own);
  apply_theme_live_pending = true;
}

struct BoxRect {
  int x;
  int y;
  int w;
  int h;
};

lv_obj_t *makeCardPanel(lv_obj_t *parent, const BoxRect &r) {
  lv_obj_t *card = lv_obj_create(parent);
  lv_obj_set_size(card, r.w, r.h);
  lv_obj_set_pos(card, r.x, r.y);
  lv_obj_set_style_bg_color(card, lv_color_hex(UI_COL_SURFACE), 0);
  lv_obj_set_style_border_width(card, UI_SS(1), 0);
  lv_obj_set_style_border_color(card, lv_color_hex(UI_COL_LINE), 0);
  lv_obj_set_style_radius(card, UI_RADIUS_BOX, 0);
  lv_obj_set_style_pad_all(card, 0, 0);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  return card;
}

void attachBrightnessSlider(lv_obj_t *parent, int x, int y, int w,
                            lv_obj_t *pct_lbl) {
  s_bright_val_lbl = pct_lbl;
  formatBrightnessPct(pct_lbl, bright_normal);

  lv_obj_t *slider = lv_slider_create(parent);
  lv_obj_set_size(slider, w, UI_HD(14, UI_SY(14)));
  lv_obj_set_pos(slider, x, y);
  lv_slider_set_range(slider, BRIGHT_MIN, BRIGHT_MAX);
  lv_slider_set_value(slider, bright_normal, LV_ANIM_OFF);
  lv_obj_set_style_bg_color(slider, lv_color_hex(UI_COL_ROW), LV_PART_MAIN);
  lv_obj_set_style_bg_color(slider, lv_color_hex(UI_COL_ACCENT),
                            LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(slider, lv_color_hex(UI_COL_ACCENT), LV_PART_KNOB);
  lv_obj_set_style_pad_all(slider, UI_HD(8, UI_SS(5)), LV_PART_KNOB);

  lv_obj_add_event_cb(
      slider,
      [](lv_event_t *e) {
        int val = lv_slider_get_value(lv_event_get_target(e));
        bright_normal = val;
        displaySetBrightness((uint8_t)val);
        prefsPutUChar("bright", (uint8_t)val);
        formatBrightnessPct(s_bright_val_lbl, val);
      },
      LV_EVENT_VALUE_CHANGED, NULL);
}

void buildTimeoutRow(lv_obj_t *parent, const BoxRect &r, int title_id,
                     int cur_val, lv_event_cb_t on_tap) {
  lv_obj_t *row = lv_obj_create(parent);
  lv_obj_set_size(row, r.w, r.h);
  lv_obj_set_pos(row, r.x, r.y);
  lv_obj_set_style_bg_color(row, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_border_width(row, UI_SS(1), 0);
  lv_obj_set_style_border_color(row, lv_color_hex(UI_COL_LINE_SOFT), 0);
  lv_obj_set_style_radius(row, UI_RADIUS_ROW, 0);
  lv_obj_set_style_pad_all(row, 0, 0);
  lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *lbl = lv_label_create(row);
  lv_label_set_text(lbl, T(title_id));
  lv_obj_set_style_text_font(lbl, UI_FONT_BODY, 0);
  lv_obj_set_style_text_color(lbl, lv_color_hex(UI_COL_INK), 0);
  lv_obj_set_width(lbl, r.w - UI_HD(146, UI_SX(136)));
  lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
  lv_obj_align(lbl, LV_ALIGN_LEFT_MID, UI_HD(14, UI_SX(12)), 0);

  lv_obj_t *btn = lv_btn_create(row);
  lv_obj_set_size(btn, UI_HD(118, UI_SX(108)), UI_HD(46, UI_SY(34)));
  lv_obj_align(btn, LV_ALIGN_RIGHT_MID, -UI_HD(10, UI_SX(8)), 0);
  lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COL_SURFACE), 0);
  lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COL_PRESS_FILL),
                            LV_STATE_PRESSED);
  lv_obj_set_style_border_width(btn, UI_SS(1), 0);
  lv_obj_set_style_border_color(btn, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_radius(btn, UI_RADIUS_BTN, 0);
  lv_obj_set_style_shadow_width(btn, 0, 0);

  lv_obj_t *val_lbl = lv_label_create(btn);
  formatMinutesLabel(val_lbl, cur_val);
  lv_obj_set_style_text_font(val_lbl, UI_FONT_SMALL, 0);
  lv_obj_set_style_text_color(val_lbl, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_center(val_lbl);

  lv_obj_add_event_cb(btn, on_tap, LV_EVENT_CLICKED, val_lbl);
}

void onDimTap(lv_event_t *e) {
  lv_obj_t *lbl = (lv_obj_t *)lv_event_get_user_data(e);
  int val =
      nextOption(DIM_OPTIONS, sizeof(DIM_OPTIONS) / sizeof(DIM_OPTIONS[0]),
                 dim_timeout_ms / 60000);
  dim_timeout_ms = val * 60000;
  prefsPutUInt("dim_min", (uint32_t)val);
  formatMinutesLabel(lbl, val);
}

void onOffTap(lv_event_t *e) {
  lv_obj_t *lbl = (lv_obj_t *)lv_event_get_user_data(e);
  int val =
      nextOption(OFF_OPTIONS, sizeof(OFF_OPTIONS) / sizeof(OFF_OPTIONS[0]),
                 off_timeout_ms / 60000);
  off_timeout_ms = val * 60000;
  prefsPutUInt("off_min", (uint32_t)val);
  formatMinutesLabel(lbl, val);
}

void onSleepTap(lv_event_t *e) {
  lv_obj_t *lbl = (lv_obj_t *)lv_event_get_user_data(e);
  int val = nextOption(SLEEP_OPTIONS,
                       sizeof(SLEEP_OPTIONS) / sizeof(SLEEP_OPTIONS[0]),
                       sleep_timeout_ms / 60000);
  sleep_timeout_ms = val * 60000;
  prefsPutUInt("sleep_min", (uint32_t)val);
  formatMinutesLabel(lbl, val);
}

lv_obj_t *makeThemeTile(lv_obj_t *parent, const BoxRect &r, UiThemeId id,
                        bool active) {
  lv_obj_t *btn = lv_btn_create(parent);
  lv_obj_set_size(btn, r.w, r.h);
  lv_obj_set_pos(btn, r.x, r.y);
  lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COL_ROW_PRESSED),
                            LV_STATE_PRESSED);
  lv_obj_set_style_border_width(btn, active ? 2 : 1, 0);
  lv_obj_set_style_border_color(
      btn, lv_color_hex(active ? UI_COL_ACCENT : UI_COL_LINE_SOFT), 0);
  lv_obj_set_style_radius(btn, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(btn, 0, 0);
  lv_obj_set_style_pad_all(btn, 0, 0);
  lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

  uint32_t cols[3] = {0, 0, 0};
  uiThemePreviewColors(id, &cols[0], &cols[1], &cols[2]);
  const int sw_sz = UI_HD(14, UI_SS(14));
  addTripleSwatch(btn, UI_HD(10, UI_SX(10)), (r.h - sw_sz) / 2, sw_sz, cols);

  const int tx = UI_HD(10, UI_SX(10)) + 3 * sw_sz + UI_HD(14, UI_SX(12));
  lv_obj_t *lbl = lv_label_create(btn);
  lv_label_set_text(lbl, T(uiThemeLabelId(id)));
  lv_obj_set_style_text_font(lbl, UI_FONT_SMALL, 0);
  lv_obj_set_style_text_color(
      lbl, lv_color_hex(active ? UI_COL_ACCENT : UI_COL_INK), 0);
  lv_obj_set_width(
      lbl, r.w - tx - (active ? UI_HD(28, UI_SX(24)) : UI_HD(8, UI_SX(6))));
  lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
  lv_obj_align(lbl, LV_ALIGN_LEFT_MID, tx, 0);

  if (active) {
    lv_obj_t *chk = lv_label_create(btn);
    lv_label_set_text(chk, LV_SYMBOL_OK);
    lv_obj_set_style_text_font(chk, UI_FONT_CAPTION, 0);
    lv_obj_set_style_text_color(chk, lv_color_hex(UI_COL_ACCENT), 0);
    lv_obj_align(chk, LV_ALIGN_RIGHT_MID, -UI_HD(10, UI_SX(8)), 0);
  }

  lv_obj_add_event_cb(
      btn,
      [](lv_event_t *e) {
        UiThemeId tid = (UiThemeId)(intptr_t)lv_event_get_user_data(e);
        applyPaletteChoice(tid);
      },
      LV_EVENT_CLICKED, (void *)(intptr_t)id);
  return btn;
}

void makePresetPill(lv_obj_t *parent, const BoxRect &r, int idx,
                    const UiThemeCustom &own) {
  const bool is_default = (idx < 0);
  const bool active = is_default
                          ? (!own.has_accent && own.tone == UI_TONE_NONE &&
                             own.strength == UI_TONE_STRENGTH_SAME)
                          : presetMatches(own, uiThemePreset((size_t)idx));

  lv_obj_t *btn = lv_btn_create(parent);
  lv_obj_set_size(btn, r.w, r.h);
  lv_obj_set_pos(btn, r.x, r.y);
  lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COL_ROW_PRESSED),
                            LV_STATE_PRESSED);
  lv_obj_set_style_border_width(btn, active ? 2 : 1, 0);
  lv_obj_set_style_border_color(
      btn, lv_color_hex(active ? UI_COL_ACCENT : UI_COL_LINE_SOFT), 0);
  lv_obj_set_style_radius(btn, UI_RADIUS_BTN, 0);
  lv_obj_set_style_shadow_width(btn, 0, 0);
  lv_obj_set_style_pad_all(btn, 0, 0);
  lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

  uint32_t g_col = 0, s_col = 0, a_col = 0;
  uiThemePreviewColors(uiThemeActive(), &g_col, &s_col, &a_col);
  if (!is_default) {
    const UiThemePreset &p = uiThemePreset((size_t)idx);
    g_col = p.ground_preview;
    a_col = p.accent;
  }

  const int sw_sz = UI_HD(16, UI_SS(14));
  lv_obj_t *sw1 = lv_obj_create(btn);
  lv_obj_set_size(sw1, sw_sz, sw_sz);
  lv_obj_set_pos(sw1, UI_HD(10, UI_SX(8)), UI_HD(8, UI_SY(6)));
  styleSwatchBox(sw1, g_col, UI_COL_LINE);

  lv_obj_t *sw2 = lv_obj_create(btn);
  lv_obj_set_size(sw2, sw_sz, sw_sz);
  lv_obj_set_pos(sw2, UI_HD(10, UI_SX(8)) + sw_sz + UI_HD(4, UI_SX(3)),
                 UI_HD(8, UI_SY(6)));
  styleSwatchBox(sw2, a_col, UI_COL_LINE);

  lv_obj_t *lbl = lv_label_create(btn);
  lv_label_set_text(lbl, is_default ? T(STR_W_THEME_SCHEME_OWN)
                                    : uiThemePreset((size_t)idx).name);
  lv_obj_set_style_text_font(lbl, UI_FONT_CAPTION, 0);
  lv_obj_set_style_text_color(
      lbl, lv_color_hex(active ? UI_COL_ACCENT : UI_COL_INK), 0);
  lv_obj_set_width(lbl, r.w - UI_HD(16, UI_SX(12)));
  lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
  lv_obj_set_pos(lbl, UI_HD(10, UI_SX(8)), UI_HD(31, UI_SY(24)));

  lv_obj_add_event_cb(
      btn,
      [](lv_event_t *e) {
        applyPresetChoice((int)(intptr_t)lv_event_get_user_data(e));
      },
      LV_EVENT_CLICKED, (void *)(intptr_t)idx);
}

void buildHdDisplayScreen() {
  const UiThemeCustom own = uiThemeCustomStored();
  const UiThemeId shown_id = uiThemeActive();

  // Left card: brightness + idle power timers + active theme summary
  lv_obj_t *left = makeCardPanel(scr_display, {24, 72, 368, 504});

  lv_obj_t *b_hdr = lv_label_create(left);
  lv_label_set_text(b_hdr, T(STR_BRIGHT_LABEL));
  lv_obj_set_style_text_font(b_hdr, UI_FONT_BODY, 0);
  lv_obj_set_style_text_color(b_hdr, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_pos(b_hdr, 18, 16);

  lv_obj_t *b_pct = lv_label_create(left);
  lv_obj_set_style_text_font(b_pct, UI_FONT_BODY, 0);
  lv_obj_set_style_text_color(b_pct, lv_color_hex(UI_COL_INK), 0);
  lv_obj_align(b_pct, LV_ALIGN_TOP_RIGHT, -18, 16);

  attachBrightnessSlider(left, 20, 56, 326, b_pct);

  buildTimeoutRow(left, {16, 102, 336, 72}, STR_DIM_LABEL,
                  dim_timeout_ms / 60000, onDimTap);
  buildTimeoutRow(left, {16, 186, 336, 72}, STR_SCREENOFF_LABEL,
                  off_timeout_ms / 60000, onOffTap);
  buildTimeoutRow(left, {16, 270, 336, 72}, STR_SLEEP_LABEL,
                  sleep_timeout_ms / 60000, onSleepTap);

  // Active look summary badge at the bottom of the left card
  lv_obj_t *sum = lv_obj_create(left);
  lv_obj_set_size(sum, 336, 128);
  lv_obj_set_pos(sum, 16, 358);
  lv_obj_set_style_bg_color(sum, lv_color_hex(UI_COL_GROUND), 0);
  lv_obj_set_style_border_width(sum, 1, 0);
  lv_obj_set_style_border_color(sum, lv_color_hex(UI_COL_LINE_SOFT), 0);
  lv_obj_set_style_radius(sum, UI_RADIUS_ROW, 0);
  lv_obj_set_style_pad_all(sum, 0, 0);
  lv_obj_clear_flag(sum, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *sum_cap = lv_label_create(sum);
  lv_label_set_text(sum_cap, T(STR_W_THEME_ACTIVE));
  lv_obj_set_style_text_font(sum_cap, UI_FONT_CAPTION, 0);
  lv_obj_set_style_text_color(sum_cap, lv_color_hex(UI_COL_INK_SOFT), 0);
  lv_obj_set_pos(sum_cap, 16, 14);

  lv_obj_t *sum_name = lv_label_create(sum);
  lv_label_set_text(sum_name, T(uiThemeLabelId(shown_id)));
  lv_obj_set_style_text_font(sum_name, UI_FONT_HEADLINE, 0);
  lv_obj_set_style_text_color(sum_name, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_width(sum_name, 304);
  lv_label_set_long_mode(sum_name, LV_LABEL_LONG_DOT);
  lv_obj_set_pos(sum_name, 16, 38);

  uint32_t active_cols[3] = {UI_COL_GROUND, UI_COL_SURFACE, UI_COL_ACCENT};
  addTripleSwatch(sum, 16, 82, 26, active_cols);

  const char *sub_txt = T(STR_W_THEME_SCHEME_OWN);
  if (own.has_accent) {
    for (size_t i = 0; i < uiThemePresetCount(); i++) {
      if (presetMatches(own, uiThemePreset(i))) {
        sub_txt = uiThemePreset(i).name;
        break;
      }
    }
  }
  lv_obj_t *sum_preset = lv_label_create(sum);
  lv_label_set_text(sum_preset, sub_txt);
  lv_obj_set_style_text_font(sum_preset, UI_FONT_SMALL, 0);
  lv_obj_set_style_text_color(sum_preset, lv_color_hex(UI_COL_INK_2), 0);
  lv_obj_set_width(sum_preset, 200);
  lv_label_set_long_mode(sum_preset, LV_LABEL_LONG_DOT);
  lv_obj_set_pos(sum_preset, 114, 86);

  // Right card: 8 themes grid + follow backend toggle + 8 preset chips
  lv_obj_t *right = makeCardPanel(scr_display, {412, 72, 588, 504});

  lv_obj_t *t_hdr = lv_label_create(right);
  lv_label_set_text(t_hdr, T(STR_W_NAV_THEME));
  lv_obj_set_style_text_font(t_hdr, UI_FONT_BODY, 0);
  lv_obj_set_style_text_color(t_hdr, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_pos(t_hdr, 18, 16);

  lv_obj_t *follow_btn = lv_btn_create(right);
  lv_obj_set_size(follow_btn, 290, 38);
  lv_obj_set_pos(follow_btn, 280, 10);
  lv_obj_set_style_bg_color(
      follow_btn, lv_color_hex(own.follow ? UI_COL_ACCENT_CHIP : UI_COL_ROW),
      0);
  lv_obj_set_style_bg_color(follow_btn, lv_color_hex(UI_COL_ROW_PRESSED),
                            LV_STATE_PRESSED);
  lv_obj_set_style_border_width(follow_btn, own.follow ? 2 : 1, 0);
  lv_obj_set_style_border_color(
      follow_btn, lv_color_hex(own.follow ? UI_COL_ACCENT : UI_COL_LINE_SOFT),
      0);
  lv_obj_set_style_radius(follow_btn, UI_RADIUS_BTN, 0);
  lv_obj_set_style_shadow_width(follow_btn, 0, 0);
  lv_obj_add_event_cb(
      follow_btn, [](lv_event_t *) { toggleFollowChoice(); }, LV_EVENT_CLICKED,
      NULL);

  char follow_buf[64];
  if (own.follow) {
    snprintf(follow_buf, sizeof(follow_buf), LV_SYMBOL_OK " %s",
             T(STR_W_THEME_FOLLOW_H));
  } else {
    snprintf(follow_buf, sizeof(follow_buf), "%s", T(STR_W_THEME_FOLLOW_H));
  }
  lv_obj_t *follow_lbl = lv_label_create(follow_btn);
  lv_label_set_text(follow_lbl, follow_buf);
  lv_obj_set_style_text_font(follow_lbl, UI_FONT_SMALL, 0);
  lv_obj_set_style_text_color(
      follow_lbl, lv_color_hex(own.follow ? UI_COL_ACCENT : UI_COL_INK_2), 0);
  lv_obj_center(follow_lbl);

  for (int i = 0; i < (int)UI_THEME_COUNT; i++) {
    const int col = i % 2;
    const int row = i / 2;
    const UiThemeId id = (UiThemeId)i;
    const bool active = (id == shown_id);
    makeThemeTile(right, {18 + col * 282, 58 + row * 64, 270, 54}, id, active);
  }

  lv_obj_t *p_hdr = lv_label_create(right);
  lv_label_set_text(p_hdr, T(STR_W_THEME_PRESETS));
  lv_obj_set_style_text_font(p_hdr, UI_FONT_SMALL, 0);
  lv_obj_set_style_text_color(p_hdr, lv_color_hex(UI_COL_CAPTION), 0);
  lv_obj_set_pos(p_hdr, 18, 326);

  // Slot 0 = theme's own, Slots 1..7 = curated presets
  const int total_slots = 1 + (int)uiThemePresetCount();
  for (int s = 0; s < total_slots && s < 8; s++) {
    const int col = s % 4;
    const int row = s / 4;
    makePresetPill(right, {18 + col * 140, 354 + row * 66, 132, 58}, s - 1,
                   own);
  }
}

void openCompactThemePicker() {
  if (s_theme_sub) {
    lv_obj_clear_flag(s_theme_sub, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  const UiThemeCustom own = uiThemeCustomStored();
  const UiThemeId shown_id = uiThemeActive();

  s_theme_sub = lv_obj_create(scr_display);
  lv_obj_set_size(s_theme_sub, DISPLAY_W_PX, DISPLAY_H_PX);
  lv_obj_set_pos(s_theme_sub, 0, 0);
  lv_obj_set_style_bg_color(s_theme_sub, lv_color_hex(UI_COL_GROUND), 0);
  lv_obj_set_style_bg_opa(s_theme_sub, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(s_theme_sub, 0, 0);
  lv_obj_set_style_radius(s_theme_sub, 0, 0);
  lv_obj_set_style_pad_all(s_theme_sub, 0, 0);
  lv_obj_clear_flag(s_theme_sub, LV_OBJ_FLAG_SCROLLABLE);
  buildSubHeader(s_theme_sub, T(STR_W_NAV_THEME), [](lv_event_t *) {
    if (s_theme_sub)
      lv_obj_add_flag(s_theme_sub, LV_OBJ_FLAG_HIDDEN);
  });

  lv_obj_t *list = lv_obj_create(s_theme_sub);
  lv_obj_set_size(list, DISPLAY_W_PX, DISPLAY_H_PX - UI_SY(52));
  lv_obj_set_pos(list, 0, UI_SY(52));
  lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(list, 0, 0);
  lv_obj_set_style_pad_hor(list, UI_SX(12), 0);
  lv_obj_set_style_pad_ver(list, UI_SY(6), 0);
  lv_obj_set_style_pad_row(list, UI_SY(6), 0);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);

  const int row_w = DISPLAY_W_PX - UI_SX(24);
  lv_obj_t *f_btn = lv_btn_create(list);
  lv_obj_set_size(f_btn, row_w, UI_SY(46));
  lv_obj_set_style_bg_color(f_btn, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_bg_color(f_btn, lv_color_hex(UI_COL_ROW_PRESSED),
                            LV_STATE_PRESSED);
  lv_obj_set_style_border_width(f_btn, own.follow ? 2 : 1, 0);
  lv_obj_set_style_border_color(
      f_btn, lv_color_hex(own.follow ? UI_COL_ACCENT : UI_COL_LINE), 0);
  lv_obj_set_style_radius(f_btn, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(f_btn, 0, 0);
  lv_obj_t *f_lbl = lv_label_create(f_btn);
  char f_buf[64];
  snprintf(f_buf, sizeof(f_buf), "%s%s", own.follow ? LV_SYMBOL_OK " " : "",
           T(STR_W_THEME_FOLLOW_H));
  lv_label_set_text(f_lbl, f_buf);
  lv_obj_set_style_text_font(f_lbl, UI_FONT_SMALL, 0);
  lv_obj_set_style_text_color(
      f_lbl, lv_color_hex(own.follow ? UI_COL_ACCENT : UI_COL_INK), 0);
  lv_obj_align(f_lbl, LV_ALIGN_LEFT_MID, UI_SX(8), 0);
  lv_obj_add_event_cb(
      f_btn, [](lv_event_t *) { toggleFollowChoice(); }, LV_EVENT_CLICKED,
      NULL);

  for (int i = 0; i < (int)UI_THEME_COUNT; i++) {
    lv_obj_t *holder = lv_obj_create(list);
    lv_obj_set_size(holder, row_w, UI_SY(46));
    lv_obj_set_style_bg_opa(holder, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(holder, 0, 0);
    lv_obj_set_style_pad_all(holder, 0, 0);
    lv_obj_clear_flag(holder, LV_OBJ_FLAG_SCROLLABLE);
    makeThemeTile(holder, {0, 0, row_w, UI_SY(46)}, (UiThemeId)i,
                  (UiThemeId)i == shown_id);
  }
}

void buildCompactDisplayScreen() {
  const int card_x = UI_SX(14);
  const int card_w = DISPLAY_W_PX - 2 * card_x;

  lv_obj_t *b_hdr = lv_label_create(scr_display);
  lv_label_set_text(b_hdr, T(STR_BRIGHT_LABEL));
  lv_obj_set_style_text_font(b_hdr, UI_FONT_SMALL, 0);
  lv_obj_set_style_text_color(b_hdr, lv_color_hex(UI_COL_INK), 0);
  lv_obj_set_pos(b_hdr, card_x, UI_SY(52));

  lv_obj_t *b_pct = lv_label_create(scr_display);
  lv_obj_set_style_text_font(b_pct, UI_FONT_SMALL, 0);
  lv_obj_set_style_text_color(b_pct, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_align(b_pct, LV_ALIGN_TOP_RIGHT, -card_x, UI_SY(52));

  attachBrightnessSlider(scr_display, card_x, UI_SY(78), card_w, b_pct);

  buildTimeoutRow(scr_display, {card_x, UI_SY(106), card_w, UI_SY(44)},
                  STR_DIM_LABEL, dim_timeout_ms / 60000, onDimTap);
  buildTimeoutRow(scr_display, {card_x, UI_SY(156), card_w, UI_SY(44)},
                  STR_SCREENOFF_LABEL, off_timeout_ms / 60000, onOffTap);
  buildTimeoutRow(scr_display, {card_x, UI_SY(206), card_w, UI_SY(44)},
                  STR_SLEEP_LABEL, sleep_timeout_ms / 60000, onSleepTap);

  // Theme row opening the in-screen picker
  lv_obj_t *t_btn = lv_btn_create(scr_display);
  lv_obj_set_size(t_btn, card_w, UI_SY(48));
  lv_obj_set_pos(t_btn, card_x, UI_SY(258));
  lv_obj_set_style_bg_color(t_btn, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_bg_color(t_btn, lv_color_hex(UI_COL_ROW_PRESSED),
                            LV_STATE_PRESSED);
  lv_obj_set_style_border_width(t_btn, UI_SS(1), 0);
  lv_obj_set_style_border_color(t_btn, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_radius(t_btn, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(t_btn, 0, 0);
  lv_obj_add_event_cb(
      t_btn, [](lv_event_t *) { openCompactThemePicker(); }, LV_EVENT_CLICKED,
      NULL);

  uint32_t cols[3] = {UI_COL_GROUND, UI_COL_SURFACE, UI_COL_ACCENT};
  addTripleSwatch(t_btn, UI_SX(10), (UI_SY(48) - UI_SS(14)) / 2, UI_SS(14),
                  cols);

  lv_obj_t *t_lbl = lv_label_create(t_btn);
  lv_label_set_text(t_lbl, T(uiThemeLabelId(uiThemeActive())));
  lv_obj_set_style_text_font(t_lbl, UI_FONT_BODY, 0);
  lv_obj_set_style_text_color(t_lbl, lv_color_hex(UI_COL_INK), 0);
  lv_obj_align(t_lbl, LV_ALIGN_LEFT_MID, UI_SX(68), 0);

  lv_obj_t *t_arr = lv_label_create(t_btn);
  lv_label_set_text(t_arr, LV_SYMBOL_RIGHT);
  lv_obj_set_style_text_font(t_arr, UI_FONT_SMALL, 0);
  lv_obj_set_style_text_color(t_arr, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_align(t_arr, LV_ALIGN_RIGHT_MID, -UI_SX(12), 0);
}

} // namespace

void buildDisplayScreen() {
  s_theme_sub = nullptr;
  s_bright_val_lbl = nullptr;
  if (scr_display) {
    lv_obj_del(scr_display);
    scr_display = nullptr;
  }

  scr_display = buildOverlayScreen();
  buildSubHeader(scr_display, T(STR_DISPLAY_TITLE),
                 [](lv_event_t *) { showSettingsScreen(); });

  if (UI_IS_HD) {
    buildHdDisplayScreen();
  } else {
    buildCompactDisplayScreen();
  }
}
