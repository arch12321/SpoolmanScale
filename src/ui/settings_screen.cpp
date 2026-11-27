#include "settings_screen.h"
#include "app/app_state.h"
#include "navigation.h"

#include <Arduino.h>
#include <lvgl.h>

#include "connection_screen.h"
#include "display_screen.h"
#include "hardware/sd_logger.h"
#include "lang.h"
#include "scale_menu.h"
#include "services/backend.h"
#include "services/ota_state.h"
#include "services/user_options.h"
#include "system_screen.h"
#include "theme.h"
#include "ui_common.h"
#include "update_badges.h"

void resetActivityTimer();

void buildSettingsScreen() {
  logSD("BUILD: SettingsScreen");
  if (sd_verbose)
    logSD("[verbose] buildSettingsScreen: start");
  releaseScreen(&scr_settings);
  scr_settings = buildOverlayScreen();

  lv_obj_t *title = lv_label_create(scr_settings);
  lv_label_set_text(title, T(STR_SETTINGS_TITLE));
  lv_obj_set_style_text_color(title, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(title, UI_FONT_18, 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, UI_SY(12));

  lv_obj_t *btn_x = lv_btn_create(scr_settings);
  lv_obj_set_size(btn_x, UI_SS(44), UI_SS(44));
  lv_obj_align(btn_x, LV_ALIGN_TOP_RIGHT, UI_SX(-4), UI_SY(2));
  lv_obj_set_style_bg_color(btn_x, lv_color_hex(UI_COL_BAD_BG), 0);
  lv_obj_set_style_bg_color(btn_x, lv_color_hex(UI_COL_BAD_BG_PRESSED),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_x, UI_RADIUS_BTN, 0);
  lv_obj_set_style_shadow_width(btn_x, 0, 0);
  lv_obj_set_style_border_width(btn_x, 0, 0);
  lv_obj_t *lbl_x = lv_label_create(btn_x);
  lv_label_set_text(lbl_x, LV_SYMBOL_CLOSE);
  lv_obj_set_style_text_color(lbl_x, lv_color_hex(UI_COL_BAD_TEXT), 0);
  lv_obj_set_style_text_font(lbl_x, UI_FONT_18, 0);
  lv_obj_center(lbl_x);
  lv_obj_add_event_cb(
      btn_x,
      [](lv_event_t *e) {
        logSD("BTN: Close -> Main");
        showMainScreen();
      },
      LV_EVENT_CLICKED, NULL);

  // Names the active backend, so it is copied through backendText first.
  char conn_sub[40];
  backendText(T(STR_TILE_CONN_SUB), conn_sub, sizeof(conn_sub));
  struct {
    const char *icon;
    const char *label;
    const char *sub;
    uint32_t col;
  } tiles[] = {
      {LV_SYMBOL_WIFI, T(STR_TILE_CONNECTION), conn_sub, UI_COL_ROW},
      // Spools first: most rows behind this tile are about spools and tags, the
      // scale's own rows close the list. The label keeps "scale" even with none
      // fitted, because the switch that turns it back on lives in there; only
      // the subtitle stops naming calibration.
      {LV_SYMBOL_DRIVE, T(STR_TILE_SCALE),
       T(g_scale_fitted ? STR_TILE_SCALE_SUB : STR_TILE_SCALE_SUB_OFF),
       UI_COL_ROW},
      {LV_SYMBOL_IMAGE, T(STR_TILE_DISPLAY), T(STR_TILE_DISPLAY_SUB),
       UI_COL_ROW},
      {LV_SYMBOL_SETTINGS, T(STR_TILE_SYSTEM), T(STR_TILE_SYSTEM_SUB),
       UI_COL_ROW},
  };
#if UI_IS_HD
  const int tx[] = {28, 524, 28, 524};
  const int ty[] = {76, 76, 330, 330};
  const int tw = 472;
  const int th = 236;
  const int ico_dy = -50;
  const int sub_dy = 42;
#else
  int tx[] = {UI_SX(8), UI_SX(242), UI_SX(8), UI_SX(242)};
  int ty[] = {UI_SY(60), UI_SY(60), UI_SY(186), UI_SY(186)};
  const int tw = UI_SX(226);
  const int th = UI_SY(118);
  const int ico_dy = UI_SY(-30);
  const int sub_dy = UI_SY(22);
#endif

  // Kept so the update dot can be anchored to it after the loop.
  lv_obj_t *tile_system = nullptr;

  for (int i = 0; i < 4; i++) {
    lv_obj_t *tile = lv_btn_create(scr_settings);
    if (i == 3)
      tile_system = tile;
    lv_obj_set_size(tile, tw, th);
    lv_obj_set_pos(tile, tx[i], ty[i]);
    lv_obj_set_style_bg_color(tile, lv_color_hex(tiles[i].col), 0);
    lv_obj_set_style_bg_color(
        tile, lv_color_hex(uiShade(tiles[i].col, UI_SHADE_PRESSED)),
        LV_STATE_PRESSED);
    lv_obj_set_style_radius(tile, UI_RADIUS_BOX, 0);
    lv_obj_set_style_shadow_width(tile, 0, 0);
    lv_obj_set_style_border_width(tile, UI_HD(1, UI_SS(1)), 0);
    lv_obj_set_style_border_color(
        tile, lv_color_hex(uiShade(tiles[i].col, UI_SHADE_BORDER)), 0);

    lv_obj_t *ico = lv_label_create(tile);
    lv_label_set_text(ico, tiles[i].icon);
    lv_obj_set_style_text_color(ico, lv_color_hex(UI_COL_ACCENT), 0);
    lv_obj_set_style_text_font(ico, UI_FONT_24, 0);
    lv_obj_align(ico, LV_ALIGN_CENTER, 0, ico_dy);

    lv_obj_t *lbl = lv_label_create(tile);
    lv_label_set_text(lbl, tiles[i].label);
    lv_obj_set_style_text_color(lbl, lv_color_hex(UI_COL_INK), 0);
    lv_obj_set_style_text_font(lbl, UI_FONT_18, 0);
    lv_obj_align(lbl, LV_ALIGN_CENTER, 0, 0);

    lv_obj_t *sub = lv_label_create(tile);
    lv_label_set_text(sub, tiles[i].sub);
    lv_obj_set_style_text_color(sub, lv_color_hex(UI_COL_CAPTION), 0);
    lv_obj_set_style_text_font(sub, UI_FONT_12, 0);
    lv_obj_align(sub, LV_ALIGN_CENTER, 0, sub_dy);

    lv_obj_add_event_cb(
        tile,
        [](lv_event_t *e) {
          intptr_t idx = (intptr_t)lv_event_get_user_data(e);
          switch (idx) {
          case 0:
            logSD("UI: Tile -> Connection");
            closeConnectionScreen();
            buildConnectionScreen();
            if (!scr_connection)
              buildConnectionScreen();
            hideAllOverlays();
            lv_obj_clear_flag(scr_connection, LV_OBJ_FLAG_HIDDEN);
            break;
          case 1:
            logSD("UI: Tile -> Scale");
            if (!scr_scale_sub)
              buildScaleSubScreen();
            if (!scr_scale_sub)
              buildScaleSubScreen();
            hideAllOverlays();
            lv_obj_clear_flag(scr_scale_sub, LV_OBJ_FLAG_HIDDEN);
            break;
          case 2:
            logSD("UI: Tile -> Display");
            if (!scr_display)
              buildDisplayScreen();
            hideAllOverlays();
            lv_obj_clear_flag(scr_display, LV_OBJ_FLAG_HIDDEN);
            break;
          case 3:
            logSD("UI: Tile -> System");
            if (!scr_system)
              buildSystemScreen();
            hideAllOverlays();
            lv_obj_clear_flag(scr_system, LV_OBJ_FLAG_HIDDEN);
            break;
          }
          resetActivityTimer();
        },
        LV_EVENT_CLICKED, (void *)(intptr_t)i);
  }

  lbl_system_badge = createUpdateBadge(tile_system);

  if (sd_verbose)
    logSD("[verbose] buildSettingsScreen: done");
}
