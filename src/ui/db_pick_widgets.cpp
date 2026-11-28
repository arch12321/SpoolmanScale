#include "ui/db_pick_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/theme.h"
#include "ui/ui_common.h"

namespace dbp {

// Shared styles keep every tile under one style object instead of per-widget
// style allocations, which otherwise exhausts the LVGL pool on large maker lists.
lv_style_t s_st_tile, s_st_tile_pressed, s_st_letter, s_st_swatch;
lv_style_t s_st_text, s_st_text_body, s_st_text_soft;
static bool s_styles_ready = false;
static uint32_t s_styles_theme_sig = 0;

void initStyles() {
  const uint32_t sig = UI_COL_GROUND ^ (UI_COL_SURFACE << 1) ^
                       (UI_COL_ACCENT << 2) ^ (UI_COL_INK << 3);
  if (s_styles_ready && s_styles_theme_sig == sig)
    return;
  if (s_styles_ready) {
    lv_style_reset(&s_st_tile);
    lv_style_reset(&s_st_tile_pressed);
    lv_style_reset(&s_st_letter);
    lv_style_reset(&s_st_swatch);
    lv_style_reset(&s_st_text);
    lv_style_reset(&s_st_text_body);
    lv_style_reset(&s_st_text_soft);
  }
  s_styles_theme_sig = sig;
  lv_style_init(&s_st_tile);
  lv_style_set_bg_opa(&s_st_tile, LV_OPA_COVER);
  lv_style_set_bg_color(&s_st_tile, lv_color_hex(UI_COL_SURFACE));
  lv_style_set_radius(&s_st_tile, UI_RADIUS_BTN);
  lv_style_set_shadow_width(&s_st_tile, 0);
  lv_style_set_border_width(&s_st_tile, UI_SS(1));
  lv_style_set_border_color(&s_st_tile, lv_color_hex(UI_COL_LINE));
  lv_style_set_pad_all(&s_st_tile, DBP_TILE_PAD);
  lv_style_init(&s_st_tile_pressed);
  lv_style_set_bg_color(&s_st_tile_pressed, lv_color_hex(UI_COL_PRESS_FILL));
  lv_style_init(&s_st_letter);
  lv_style_set_bg_opa(&s_st_letter, LV_OPA_COVER);
  lv_style_set_bg_color(&s_st_letter, lv_color_hex(UI_COL_ROW));
  lv_style_set_radius(&s_st_letter, UI_RADIUS_INPUT);
  lv_style_set_shadow_width(&s_st_letter, 0);
  lv_style_init(&s_st_swatch);
  lv_style_set_radius(&s_st_swatch, UI_RADIUS_INPUT);
  lv_style_set_border_width(&s_st_swatch, UI_SS(1));
  lv_style_set_border_color(&s_st_swatch, lv_color_hex(UI_COL_POPUP_BORDER));
  lv_style_set_pad_all(&s_st_swatch, 0);
  lv_style_init(&s_st_text);
  lv_style_set_text_font(&s_st_text, UI_FONT_SMALL);
  lv_style_set_text_color(&s_st_text, lv_color_hex(UI_COL_INK));
  lv_style_init(&s_st_text_body);
  lv_style_set_text_font(&s_st_text_body, UI_FONT_BODY);
  lv_style_set_text_color(&s_st_text_body, lv_color_hex(UI_COL_INK));
  lv_style_init(&s_st_text_soft);
  lv_style_set_text_font(&s_st_text_soft, UI_FONT_CAPTION);
  lv_style_set_text_color(&s_st_text_soft, lv_color_hex(UI_COL_INK_SOFT));
  s_styles_ready = true;
}

static lv_obj_t *headButton(lv_obj_t *head, bool close) {
  lv_obj_t *b = lv_btn_create(head);
  lv_obj_set_size(b, DBP_HEAD_BTN, DBP_HEAD_BTN);
  if (close)
    lv_obj_align(b, LV_ALIGN_TOP_RIGHT, -DBP_GAP, DBP_GAP);
  else
    lv_obj_set_pos(b, DBP_GAP, DBP_GAP);
  lv_obj_set_style_bg_color(
      b, lv_color_hex(close ? UI_COL_BAD_BG : UI_COL_SURFACE), 0);
  lv_obj_set_style_bg_color(
      b, lv_color_hex(close ? UI_COL_BAD_BG_PRESSED : UI_COL_PRESS_FILL),
      LV_STATE_PRESSED);
  lv_obj_set_style_radius(b, UI_RADIUS_BTN, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_border_width(b, 0, 0);
  lv_obj_add_event_cb(b, onNav, LV_EVENT_CLICKED,
                      navData(close ? NAV_CLOSE : NAV_BACK, 0));
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, close ? LV_SYMBOL_CLOSE : LV_SYMBOL_LEFT);
  lv_obj_set_style_text_color(
      l, lv_color_hex(close ? UI_COL_BAD_TEXT : UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(l, UI_FONT_TITLE, 0);
  lv_obj_center(l);
  return b;
}

void buildFrame() {
  s_scr = lv_obj_create(lv_scr_act());
  lv_obj_set_size(s_scr, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_pos(s_scr, 0, 0);
  lv_obj_set_style_bg_color(s_scr, lv_color_hex(UI_COL_GROUND), 0);
  lv_obj_set_style_border_width(s_scr, 0, 0);
  lv_obj_set_style_radius(s_scr, 0, 0);
  lv_obj_set_style_pad_all(s_scr, 0, 0);
  lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

  headButton(s_scr, false);
  headButton(s_scr, true);
  s_title = lv_label_create(s_scr);
  lv_obj_set_style_text_color(s_title, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(s_title, UI_FONT_BODY, 0);
  lv_label_set_long_mode(s_title, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_align(s_title, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_width(s_title, LV_HOR_RES - 2 * (DBP_HEAD_BTN + 2 * DBP_GAP));
  lv_obj_align(s_title, LV_ALIGN_TOP_MID, 0, (DBP_HEAD_H - UI_SY(20)) / 2);

  lv_obj_t *rule = lv_obj_create(s_scr);
  lv_obj_set_size(rule, LV_HOR_RES, UI_SS(1));
  lv_obj_set_pos(rule, 0, DBP_HEAD_H);
  lv_obj_set_style_bg_color(rule, lv_color_hex(UI_COL_LINE), 0);
  lv_obj_set_style_border_width(rule, 0, 0);
  lv_obj_set_style_radius(rule, 0, 0);
  lv_obj_set_style_pad_all(rule, 0, 0);
}

lv_obj_t *makeBody(int y, int h) {
  s_body = lv_obj_create(s_scr);
  lv_obj_set_size(s_body, DBP_BODY_W, h);
  lv_obj_set_pos(s_body, (LV_HOR_RES - DBP_BODY_W) / 2, y);
  lv_obj_set_style_bg_opa(s_body, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(s_body, 0, 0);
  lv_obj_set_style_radius(s_body, 0, 0);
  lv_obj_set_style_pad_all(s_body, UI_SS(2), 0);
  lv_obj_set_style_pad_row(s_body, DBP_GAP, 0);
  lv_obj_set_style_pad_column(s_body, DBP_GAP, 0);
  lv_obj_set_flex_flow(s_body, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_scroll_dir(s_body, LV_DIR_VER);
  return s_body;
}

lv_obj_t *newBody(int y, int h) {
  if (s_body)
    lv_obj_del(s_body);
  if (s_strip)
    lv_obj_del(s_strip);
  s_strip = nullptr;
  memset(s_letter_btn, 0, sizeof(s_letter_btn));
  return makeBody(y, h);
}

void setTitle(const char *text) {
  if (s_title)
    lv_label_set_text(s_title, text);
}

void caption(lv_obj_t *parent, const char *text) {
  lv_obj_t *l = lv_label_create(parent);
  lv_label_set_text(l, text);
  lv_obj_set_width(l, DBP_ROW_W);
  lv_obj_set_style_text_color(l, lv_color_hex(UI_COL_CAPTION), 0);
  lv_obj_set_style_text_font(l, UI_FONT_SMALL, 0);
  lv_obj_set_style_pad_top(l, DBP_GAP, 0);
}

void showMessage(const char *text) {
  lv_obj_t *body = newBody(DBP_BODY_Y, DBP_BODY_H);
  lv_obj_t *l = lv_label_create(body);
  lv_label_set_text(l, text);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(l, DBP_ROW_W);
  lv_obj_set_style_text_color(l, lv_color_hex(UI_COL_INK_SOFT), 0);
  lv_obj_set_style_text_font(l, UI_FONT_BODY, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_pad_top(l, DBP_BODY_H / 3, 0);
}

lv_obj_t *tile(lv_obj_t *parent, int w, int h, DbpNav nav, int arg) {
  lv_obj_t *b = lv_btn_create(parent);
  lv_obj_set_size(b, w, h);
  lv_obj_add_style(b, &s_st_tile, 0);
  lv_obj_add_style(b, &s_st_tile_pressed, LV_STATE_PRESSED);
  lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
  lv_obj_add_event_cb(b, onNav, LV_EVENT_CLICKED, navData(nav, arg));
  return b;
}

lv_obj_t *labelTile(lv_obj_t *parent, int w, int h, const char *text,
                    lv_style_t *look) {
  lv_obj_t *l = lv_label_create(parent);
  lv_label_set_text(l, text);
  lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  lv_obj_set_size(l, w, h);
  lv_obj_add_style(l, look, 0);
  lv_obj_add_style(l, &s_st_tile_pressed, LV_STATE_PRESSED);
  lv_obj_add_style(l, &s_st_text, 0);
  // One line, centred: what the line does not fill is padding above and below.
  const int line_h = lv_font_get_line_height(UI_FONT_SMALL);
  lv_obj_set_style_pad_top(l, (h - line_h) / 2, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_add_flag(l, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
  return l;
}

lv_obj_t *tileText(lv_obj_t *t, const char *text, lv_style_t *style,
                   lv_align_t align, int y) {
  lv_obj_t *l = lv_label_create(t);
  lv_label_set_text(l, text);
  lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
  lv_obj_set_width(l, lv_obj_get_style_width(t, 0) -
                          2 * (DBP_TILE_PAD + UI_SS(1)));
  lv_obj_add_style(l, style, 0);
  // One line: the dots need a height to end at, or the text wraps.
  lv_obj_set_height(l,
                    lv_font_get_line_height(lv_obj_get_style_text_font(l, 0)));
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(l, align, 0, y);
  return l;
}

lv_obj_t *swatch(lv_obj_t *parent, int w, int h, const FdbEntry &e) {
  lv_obj_t *sw = lv_obj_create(parent);
  lv_obj_set_size(sw, w, h);
  lv_obj_add_style(sw, &s_st_swatch, 0);
  lv_obj_clear_flag(sw, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(sw, LV_OBJ_FLAG_CLICKABLE);
  char rgba[10];
  // A clear filament as the glass fade swatchPaint() draws for a clear tag.
  snprintf(rgba, sizeof(rgba), "%s%s", e.hex[0],
           e.family == CF_CLEAR ? "00" : "");
  swatchPaintHex(sw, rgba);
  if (e.ncolors >= 2) {
    lv_obj_set_style_bg_grad_color(
        sw, lv_color_hex(strtoul(e.hex[1], nullptr, 16)), 0);
    lv_obj_set_style_bg_grad_dir(sw, LV_GRAD_DIR_VER, 0);
  }
  return sw;
}

} // namespace dbp
