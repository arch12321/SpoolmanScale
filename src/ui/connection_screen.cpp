#include "connection_screen.h"
#include "app/app_state.h"
#include "app/deferred_actions.h"
#include "navigation.h"

#include <Arduino.h>
#include <lvgl.h>

#include "hardware/sd_logger.h"
#include "lang.h"
#include "services/backend.h"
#include "services/ble_service.h"
#include "theme.h"
#include "ui_common.h"

void closeConnectionScreen() {
  if (scr_connection) {
    lv_obj_del(scr_connection);
    scr_connection = nullptr;
  }
}

void buildConnectionScreen() {
  logSD("BUILD: ConnectionScreen");
  if (sd_verbose)
    logSD("[verbose] buildConnectionScreen: start");
  releaseScreen(&scr_connection);
  scr_connection = buildOverlayScreen();
  buildSubHeader(scr_connection, T(STR_TILE_CONNECTION), [](lv_event_t *e) {
    logSD("BTN: Back -> Settings");
    showSettingsScreen();
  });

#if UI_IS_HD
  // 2x2 grid using the full 1024x600 canvas cleanly.
  const int TILE_W = 472, TILE_H = 236;
  const int X1 = 28, X2 = 524;
  const int Y1 = 76, Y2 = 330;
  const int HALF_SUB_W = TILE_W - 36;
  const int ICO_DY = -50, LBL_DY = 2, SUB_DY = 44;
  const int SP_X = X1, SP_Y = Y2, SP_W = TILE_W;
  const int OPTS_X = X2, OPTS_Y = Y2, OPTS_W = TILE_W;
#else
  // Three rows of 80 px tiles. WiFi and Bluetooth share the first row, which
  // is what makes room for the fourth: the way straight into the current
  // filament manager's options, one tap shorter than through its screen.
  const int TILE_W = UI_SX(222), TILE_H = UI_SY(80);
  const int X1 = UI_SX(12), X2 = X1 + TILE_W + UI_SX(12);
  const int Y1 = UI_SY(54);
  const int HALF_SUB_W = TILE_W - UI_SX(16);
  const int ICO_DY = UI_SY(-24), LBL_DY = UI_SY(4), SUB_DY = UI_SY(26);
  const int SP_X = X1, SP_Y = UI_SY(142), SP_W = UI_SX(456);
  const int OPTS_X = X1, OPTS_Y = UI_SY(230), OPTS_W = UI_SX(456);
#endif

  // WiFi. A small menu of its own behind the tile, setup and status, so the
  // tile stays what it says: the way to the WiFi settings.
  lv_obj_t *btn_wifi = lv_btn_create(scr_connection);
  lv_obj_set_size(btn_wifi, TILE_W, TILE_H);
  lv_obj_set_pos(btn_wifi, X1, Y1);
  lv_obj_set_style_bg_color(btn_wifi, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_bg_color(btn_wifi, lv_color_hex(UI_COL_ROW_PRESS_FILL),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_wifi, UI_RADIUS_BOX, 0);
  lv_obj_set_style_shadow_width(btn_wifi, 0, 0);
  lv_obj_set_style_border_width(btn_wifi, UI_HD(1, UI_SS(1)), 0);
  lv_obj_set_style_border_color(btn_wifi, lv_color_hex(UI_COL_ROW_PRESSED), 0);
  {
    lv_obj_t *ico = lv_label_create(btn_wifi);
    lv_label_set_text(ico, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_color(ico, lv_color_hex(UI_COL_ACCENT), 0);
    lv_obj_set_style_text_font(ico, UI_FONT_ICON, 0);
    lv_obj_align(ico, LV_ALIGN_CENTER, 0, ICO_DY);
    lv_obj_t *lbl = lv_label_create(btn_wifi);
    lv_label_set_text(lbl, T(STR_BTN_WIFI_SETTINGS));
    lv_obj_set_style_text_color(lbl, lv_color_hex(UI_COL_INK), 0);
    lv_obj_set_style_text_font(lbl, UI_FONT_TITLE, 0);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, LBL_DY);
    lv_obj_t *sub = lv_label_create(btn_wifi);
    lv_label_set_text(sub,
                      cfg_wifi_ssid[0] ? cfg_wifi_ssid : T(STR_BTN_WIFI_NONE));
    lv_obj_set_style_text_color(sub, lv_color_hex(UI_COL_CAPTION), 0);
    lv_obj_set_style_text_font(sub, UI_FONT_SMALL, 0);
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    // An SSID can be 32 characters; on a half tile it is cut with dots.
    lv_obj_set_width(sub, HALF_SUB_W);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_DOT);
    lv_obj_align(sub, LV_ALIGN_CENTER, 0, SUB_DY);
  }
  lv_obj_add_event_cb(
      btn_wifi,
      [](lv_event_t *e) {
        logSD("BTN: Conn -> WiFi menu");
        show_wifi_menu_pending = true;
      },
      LV_EVENT_CLICKED, NULL);

  // Bluetooth. The subtitle is the master switch, so the state can be read
  // here without opening the screen.
  lv_obj_t *btn_bt = lv_btn_create(scr_connection);
  lv_obj_set_size(btn_bt, TILE_W, TILE_H);
  lv_obj_set_pos(btn_bt, X2, Y1);
  lv_obj_set_style_bg_color(btn_bt, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_bg_color(btn_bt, lv_color_hex(UI_COL_ROW_PRESS_FILL),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_bt, UI_RADIUS_BOX, 0);
  lv_obj_set_style_shadow_width(btn_bt, 0, 0);
  lv_obj_set_style_border_width(btn_bt, UI_HD(1, UI_SS(1)), 0);
  lv_obj_set_style_border_color(btn_bt, lv_color_hex(UI_COL_ROW_PRESSED), 0);
  {
    lv_obj_t *ico = lv_label_create(btn_bt);
    lv_label_set_text(ico, LV_SYMBOL_BLUETOOTH);
    lv_obj_set_style_text_color(ico, lv_color_hex(UI_COL_ACCENT), 0);
    lv_obj_set_style_text_font(ico, UI_FONT_ICON, 0);
    lv_obj_align(ico, LV_ALIGN_CENTER, 0, ICO_DY);
    lv_obj_t *lbl = lv_label_create(btn_bt);
    lv_label_set_text(lbl, T(STR_BT_TITLE));
    lv_obj_set_style_text_color(lbl, lv_color_hex(UI_COL_INK), 0);
    lv_obj_set_style_text_font(lbl, UI_FONT_TITLE, 0);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, LBL_DY);
    lv_obj_t *sub = lv_label_create(btn_bt);
    lv_label_set_text(sub, T(bleEnabled() ? STR_ON : STR_OFF));
    lv_obj_set_style_text_color(sub, lv_color_hex(UI_COL_CAPTION), 0);
    lv_obj_set_style_text_font(sub, UI_FONT_SMALL, 0);
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(sub, HALF_SUB_W);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_DOT);
    lv_obj_align(sub, LV_ALIGN_CENTER, 0, SUB_DY);
  }
  lv_obj_add_event_cb(
      btn_bt,
      [](lv_event_t *e) {
        logSD("BTN: Conn -> Bluetooth");
        show_bluetooth_pending = true;
      },
      LV_EVENT_CLICKED, NULL);

  lv_obj_t *btn_sp = lv_btn_create(scr_connection);
  lv_obj_set_size(btn_sp, SP_W, TILE_H);
  lv_obj_set_pos(btn_sp, SP_X, SP_Y);
  lv_obj_set_style_bg_color(btn_sp, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_bg_color(btn_sp, lv_color_hex(UI_COL_ROW_PRESS_FILL),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_sp, UI_RADIUS_BOX, 0);
  lv_obj_set_style_shadow_width(btn_sp, 0, 0);
  lv_obj_set_style_border_width(btn_sp, UI_HD(1, UI_SS(1)), 0);
  lv_obj_set_style_border_color(btn_sp, lv_color_hex(UI_COL_ROW_PRESSED), 0);
  {
    lv_obj_t *ico = lv_label_create(btn_sp);
    lv_label_set_text(ico, LV_SYMBOL_SETTINGS);
    lv_obj_set_style_text_color(ico, lv_color_hex(UI_COL_ACCENT), 0);
    lv_obj_set_style_text_font(ico, UI_FONT_24, 0);
    lv_obj_align(ico, LV_ALIGN_CENTER, 0, ICO_DY);
    char buf_backend[32];
    copyT(buf_backend, sizeof(buf_backend), STR_BACKEND_TITLE);
    lv_obj_t *lbl = lv_label_create(btn_sp);
    lv_label_set_text(lbl, buf_backend);
    lv_obj_set_style_text_color(lbl, lv_color_hex(UI_COL_INK), 0);
    lv_obj_set_style_text_font(lbl, UI_FONT_18, 0);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, LBL_DY);
    // Shows which backend is active and where it lives, so the user does
    // not have to open the screen to find out.
    char buf_sub[80];
    const char *host = backendHost();
    snprintf(buf_sub, sizeof(buf_sub), "%s  %s", backendName(),
             (host && host[0]) ? host : T(STR_BTN_WIFI_NONE));
    lv_obj_t *sub = lv_label_create(btn_sp);
    lv_label_set_text(sub, buf_sub);
    lv_obj_set_style_text_color(sub, lv_color_hex(UI_COL_CAPTION), 0);
    lv_obj_set_style_text_font(sub, UI_FONT_14, 0);
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(sub, SP_W - 24);
    lv_label_set_long_mode(sub, LV_LABEL_LONG_DOT);
    lv_obj_align(sub, LV_ALIGN_CENTER, 0, SUB_DY);
  }
  lv_obj_add_event_cb(
      btn_sp,
      [](lv_event_t *e) {
        logSD("BTN: Conn -> Backend");
        show_backend_pending = true;
      },
      LV_EVENT_CLICKED, NULL);

  // Straight into the active filament manager's options. The same screen the
  // "More options" button on the backend screen opens, one tap earlier; the
  // tile says which backend's options those are.
  lv_obj_t *btn_opts = lv_btn_create(scr_connection);
  lv_obj_set_size(btn_opts, OPTS_W, TILE_H);
  lv_obj_set_pos(btn_opts, OPTS_X, OPTS_Y);
  lv_obj_set_style_bg_color(btn_opts, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_bg_color(btn_opts, lv_color_hex(UI_COL_ROW_PRESS_FILL),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_opts, UI_RADIUS_BOX, 0);
  lv_obj_set_style_shadow_width(btn_opts, 0, 0);
  lv_obj_set_style_border_width(btn_opts, UI_HD(1, UI_SS(1)), 0);
  lv_obj_set_style_border_color(btn_opts, lv_color_hex(UI_COL_ROW_PRESSED), 0);
  {
    lv_obj_t *ico = lv_label_create(btn_opts);
    lv_label_set_text(ico, LV_SYMBOL_LIST);
    lv_obj_set_style_text_color(ico, lv_color_hex(UI_COL_ACCENT), 0);
    lv_obj_set_style_text_font(ico, UI_FONT_ICON, 0);
    lv_obj_align(ico, LV_ALIGN_CENTER, 0, ICO_DY);
    char buf_opts[40];
    copyT(buf_opts, sizeof(buf_opts), STR_BTN_MORE_OPTIONS);
    lv_obj_t *lbl = lv_label_create(btn_opts);
    lv_label_set_text(lbl, buf_opts);
    lv_obj_set_style_text_color(lbl, lv_color_hex(UI_COL_INK), 0);
    lv_obj_set_style_text_font(lbl, UI_FONT_TITLE, 0);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, LBL_DY);
    lv_obj_t *sub = lv_label_create(btn_opts);
    lv_label_set_text(sub, backendName());
    lv_obj_set_style_text_color(sub, lv_color_hex(UI_COL_CAPTION), 0);
    lv_obj_set_style_text_font(sub, UI_FONT_SMALL, 0);
    lv_obj_set_style_text_align(sub, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(sub, LV_ALIGN_CENTER, 0, SUB_DY);
  }
  lv_obj_add_event_cb(
      btn_opts,
      [](lv_event_t *e) {
        logSD("BTN: Conn -> Backend options");
        if (backendIsFilaMan())
          show_filaman_options_pending = true;
        else if (backendIsBamBuddy())
          show_bambuddy_options_pending = true;
        else
          show_spoolman_options_pending = true;
      },
      LV_EVENT_CLICKED, NULL);

  if (sd_verbose)
    logSD("[verbose] buildConnectionScreen: done");
}
