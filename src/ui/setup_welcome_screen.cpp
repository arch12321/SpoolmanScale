#include "setup_welcome_screen.h"
#include "app/app_state.h"
#include "app/deferred_actions.h"
#include "navigation.h"

#include <Arduino.h>
#include <cstring>
#include <lvgl.h>

#include "hardware/sd_logger.h"
#include "lang.h"
#include "services/backend.h"
#include "services/prefs_store.h"
#include "services/time_service.h"
#include "services/wifi_manager.h"
#include "theme.h"
#include "timezone_screen.h"
#include "ui_common.h"
#include "wifi_setup_screen.h"

// The choice, held across rebuilds of the screen: picking a language restyles
// the buttons, and coming back from the time zone picker rebuilds it whole.
// -1 means "not worked out yet".
static int wel_lang_sel =
    -1; // 0 = DE, 1 = EN, 2 = FR, same values as the "lang" key
static int wel_tz_sel = -1; // index into TZ_LIST
static bool wel_tz_touched = false;

static lv_obj_t *wel_btn_en = nullptr, *wel_lbl_en = nullptr;
static lv_obj_t *wel_btn_de = nullptr, *wel_lbl_de = nullptr;
static lv_obj_t *wel_btn_fr = nullptr, *wel_lbl_fr = nullptr;
static lv_obj_t *wel_lbl_tz = nullptr;

static void welStyleLangBtn(lv_obj_t *btn, lv_obj_t *lbl, bool active) {
  if (!btn || !lbl)
    return;
  lv_obj_set_style_bg_color(
      btn, lv_color_hex(active ? UI_COL_CHOICE_BG : UI_COL_SURFACE), 0);
  lv_obj_set_style_border_color(
      btn, lv_color_hex(active ? UI_COL_ACCENT : UI_COL_LINE), 0);
  lv_obj_set_style_text_color(
      lbl, lv_color_hex(active ? UI_COL_ACCENT : UI_COL_CAPTION), 0);
}

// Restyles in place rather than rebuilding: a rebuild from a button's own
// callback is avoidable here, and the screen has nothing else to re-read.
static void welRefresh() {
  welStyleLangBtn(wel_btn_en, wel_lbl_en, wel_lang_sel == 1);
  welStyleLangBtn(wel_btn_de, wel_lbl_de, wel_lang_sel == 0);
  welStyleLangBtn(wel_btn_fr, wel_lbl_fr, wel_lang_sel == 2);
  if (wel_lbl_tz && wel_tz_sel >= 0 && (size_t)wel_tz_sel < TZ_COUNT) {
    char buf[48];
    strncpy(buf, TZ_LIST[wel_tz_sel].name, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    lv_label_set_text(wel_lbl_tz, buf);
  }
}

void showWelcomeScreen() {
  logSD("SHOW: WelcomeScreen");
  logSD("UI: Screen -> Welcome");
  hideAllOverlays();
  if (!scr_welcome)
    buildWelcomeScreen();
  lv_obj_clear_flag(scr_welcome, LV_OBJ_FLAG_HIDDEN);
}

void buildWelcomeScreen() {
  logSD("BUILD: WelcomeScreen");
  releaseScreen(&scr_welcome);
  scr_welcome = lv_obj_create(lv_scr_act());
  lv_obj_set_size(scr_welcome, DISPLAY_W_PX, DISPLAY_H_PX);
  lv_obj_set_pos(scr_welcome, 0, 0);
  lv_obj_add_flag(scr_welcome, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_radius(scr_welcome, 0, 0);
  lv_obj_set_style_border_width(scr_welcome, 0, 0);
  lv_obj_set_style_pad_all(scr_welcome, 0, 0);
  lv_obj_clear_flag(scr_welcome, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(scr_welcome, lv_color_hex(UI_COL_GROUND), 0);

  // First time through: start from whatever the device already believes.
  // The enum values are the stored values, so this needs no mapping and stays
  // right whatever languages exist.
  if (wel_lang_sel < 0)
    wel_lang_sel = (int)g_lang;
  if (wel_tz_sel < 0) {
    const int stored = timeZoneIndex();
    wel_tz_sel = (stored >= 0)
                     ? stored
                     : timeZoneDefaultIndexForLang((uint8_t)wel_lang_sel);
  }
  // Coming back from the picker, which writes its choice straight to storage.
  if (wel_tz_touched) {
    const int stored = timeZoneIndex();
    if (stored >= 0)
      wel_tz_sel = stored;
  }

  lv_obj_t *lbl_logo = lv_label_create(scr_welcome);
  lv_label_set_text(lbl_logo, "SpoolmanScale");
  lv_obj_set_style_text_color(lbl_logo, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(lbl_logo, UI_FONT_24, 0);
  lv_obj_align(lbl_logo, LV_ALIGN_TOP_MID, 0, UI_SY(12));

  lv_obj_t *lbl_sub = lv_label_create(scr_welcome);
  lv_label_set_text(lbl_sub, T(STR_WELCOME_LANG_TITLE));
  lv_obj_set_style_text_color(lbl_sub, lv_color_hex(UI_COL_CAPTION), 0);
  lv_obj_set_style_text_font(lbl_sub, UI_FONT_16, 0);
  lv_obj_align(lbl_sub, LV_ALIGN_TOP_MID, 0, UI_SY(46));

  if (cfg_lang_set) {
    lv_obj_t *btn_x = lv_btn_create(scr_welcome);
    lv_obj_set_size(btn_x, UI_SS(44), UI_SS(44));
    lv_obj_align(btn_x, LV_ALIGN_TOP_RIGHT, UI_SX(-4), UI_SY(2));
    lv_obj_set_style_bg_color(btn_x, lv_color_hex(UI_COL_BAD_BG), 0);
    lv_obj_set_style_bg_color(btn_x, lv_color_hex(UI_COL_BAD_BG_PRESSED),
                              LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_x, UI_SS(8), 0);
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
  }

  // ---- language, a choice now rather than an action ------------------
  // Three buttons on one row: 8 px margins, two 10 px gaps, so
  // (480 - 16 - 20) / 3 = 148. Nothing else on this screen moves. The labels
  // drop their "EN " / "DE " prefix to make room - "Deutsch" is 76 px at this
  // font and "Français" 76, well inside 148.
  const int COL_W = UI_HD(760, UI_SX(464));
  const int COL_X = (DISPLAY_W_PX - COL_W) / 2;
  const int LB_GAP = UI_HD(20, UI_SX(10));
  const int LB_W = (COL_W - 2 * LB_GAP) / 3;
  const int LB_H = UI_HD(72, UI_SY(52));
  const int LB_Y = UI_HD(124, UI_SY(76));
  const int LB_X_EN = COL_X;
  const int LB_X_DE = COL_X + LB_W + LB_GAP;
  const int LB_X_FR = COL_X + 2 * (LB_W + LB_GAP);

  wel_btn_en = lv_btn_create(scr_welcome);
  lv_obj_set_size(wel_btn_en, LB_W, LB_H);
  lv_obj_set_pos(wel_btn_en, LB_X_EN, LB_Y);
  lv_obj_set_style_bg_color(wel_btn_en, lv_color_hex(UI_COL_CHOICE_BG_PRESSED),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(wel_btn_en, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(wel_btn_en, 0, 0);
  lv_obj_set_style_border_width(wel_btn_en, UI_SS(2), 0);
  wel_lbl_en = lv_label_create(wel_btn_en);
  lv_label_set_text(wel_lbl_en, "English");
  lv_obj_set_style_text_font(wel_lbl_en, UI_FONT_18, 0);
  lv_obj_center(wel_lbl_en);
  lv_obj_add_event_cb(
      wel_btn_en,
      [](lv_event_t *e) {
        wel_lang_sel = 1;
        // Only until the owner says otherwise. After that the language stops
        // moving the zone, or picking one would be undone by a second thought
        // about the language.
        if (!wel_tz_touched)
          wel_tz_sel = timeZoneDefaultIndexForLang(1);
        welRefresh();
      },
      LV_EVENT_CLICKED, NULL);

  wel_btn_de = lv_btn_create(scr_welcome);
  lv_obj_set_size(wel_btn_de, LB_W, LB_H);
  lv_obj_set_pos(wel_btn_de, LB_X_DE, LB_Y);
  lv_obj_set_style_bg_color(wel_btn_de, lv_color_hex(UI_COL_PRESS_FILL),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(wel_btn_de, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(wel_btn_de, 0, 0);
  lv_obj_set_style_border_width(wel_btn_de, UI_SS(2), 0);
  wel_lbl_de = lv_label_create(wel_btn_de);
  lv_label_set_text(wel_lbl_de, "Deutsch");
  lv_obj_set_style_text_font(wel_lbl_de, UI_FONT_18, 0);
  lv_obj_center(wel_lbl_de);
  lv_obj_add_event_cb(
      wel_btn_de,
      [](lv_event_t *e) {
        wel_lang_sel = 0;
        if (!wel_tz_touched)
          wel_tz_sel = timeZoneDefaultIndexForLang(0);
        welRefresh();
      },
      LV_EVENT_CLICKED, NULL);

  // The cedilla comes from the Latin-1 supplement reached through the font's
  // fallback, so this label needs src/fonts/lv_font_fr_supp_18.c to be present.
  // This is the first screen a French owner sees, so a missing glyph would show
  // as a hollow rectangle before anything else could be trusted.
  wel_btn_fr = lv_btn_create(scr_welcome);
  lv_obj_set_size(wel_btn_fr, LB_W, LB_H);
  lv_obj_set_pos(wel_btn_fr, LB_X_FR, LB_Y);
  lv_obj_set_style_bg_color(wel_btn_fr, lv_color_hex(UI_COL_PRESS_FILL),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(wel_btn_fr, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(wel_btn_fr, 0, 0);
  lv_obj_set_style_border_width(wel_btn_fr, UI_SS(2), 0);
  wel_lbl_fr = lv_label_create(wel_btn_fr);
  lv_label_set_text(wel_lbl_fr, "Français");
  lv_obj_set_style_text_font(wel_lbl_fr, UI_FONT_18, 0);
  lv_obj_center(wel_lbl_fr);
  lv_obj_add_event_cb(
      wel_btn_fr,
      [](lv_event_t *e) {
        wel_lang_sel = 2;
        if (!wel_tz_touched)
          wel_tz_sel = timeZoneDefaultIndexForLang(2);
        welRefresh();
      },
      LV_EVENT_CLICKED, NULL);

  // ---- time zone, asked here so the clock is right from the first boot ----
  lv_obj_t *lbl_tzc = lv_label_create(scr_welcome);
  {
    char buf[32];
    copyT(buf, sizeof(buf), STR_TZ_TITLE);
    lv_label_set_text(lbl_tzc, buf);
  }
  lv_obj_set_style_text_color(lbl_tzc, lv_color_hex(UI_COL_INK_2), 0);
  lv_obj_set_style_text_font(lbl_tzc, UI_FONT_14, 0);
  lv_obj_set_pos(lbl_tzc, COL_X + UI_HD(6, UI_SX(4)), UI_HD(226, UI_SY(140)));

  lv_obj_t *btn_tz = lv_btn_create(scr_welcome);
  lv_obj_set_size(btn_tz, COL_W, UI_HD(64, UI_SY(44)));
  lv_obj_set_pos(btn_tz, COL_X, UI_HD(260, UI_SY(160)));
  lv_obj_set_style_bg_color(btn_tz, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_bg_color(btn_tz, lv_color_hex(UI_COL_ROW_PRESS_FILL),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_tz, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(btn_tz, 0, 0);
  lv_obj_set_style_border_width(btn_tz, UI_SS(1), 0);
  lv_obj_set_style_border_color(btn_tz, lv_color_hex(UI_COL_ROW_PRESSED), 0);

  wel_lbl_tz = lv_label_create(btn_tz);
  lv_label_set_text(wel_lbl_tz, "");
  lv_obj_set_style_text_color(wel_lbl_tz, lv_color_hex(UI_COL_INK), 0);
  lv_obj_set_style_text_font(wel_lbl_tz, UI_FONT_16, 0);
  lv_obj_align(wel_lbl_tz, LV_ALIGN_LEFT_MID, UI_HD(20, UI_SX(14)), 0);

  lv_obj_t *lbl_tz_arr = lv_label_create(btn_tz);
  lv_label_set_text(lbl_tz_arr, LV_SYMBOL_RIGHT);
  lv_obj_set_style_text_color(lbl_tz_arr, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(lbl_tz_arr, UI_FONT_16, 0);
  lv_obj_align(lbl_tz_arr, LV_ALIGN_RIGHT_MID, UI_HD(-20, UI_SX(-14)), 0);

  lv_obj_add_event_cb(
      btn_tz,
      [](lv_event_t *e) {
        logSD("BTN: Welcome -> Time zone");
        // The picker reads and writes storage, and the language is not saved
        // yet, so the pre-selection has to be put there first or the picker
        // would show the zone of the language being replaced.
        if (wel_tz_sel >= 0 && (size_t)wel_tz_sel < TZ_COUNT) {
          timeZoneSet(TZ_LIST[wel_tz_sel].tz);
        }
        wel_tz_touched = true;
        setTimeZoneReturnToWelcome(true);
        show_timezone_pending = true;
      },
      LV_EVENT_CLICKED, NULL);

  lv_obj_t *lbl_hint = lv_label_create(scr_welcome);
  lv_label_set_text(lbl_hint, T(STR_WELCOME_LANG_HINT));
  lv_obj_set_style_text_color(lbl_hint, lv_color_hex(UI_COL_INK_FAINT), 0);
  lv_obj_set_style_text_font(lbl_hint, UI_FONT_12, 0);
  lv_obj_set_style_text_align(lbl_hint, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(lbl_hint, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(lbl_hint, COL_W);
  lv_obj_align(lbl_hint, LV_ALIGN_TOP_MID, 0, UI_HD(352, UI_SY(214)));

  // ---- one commit point for both answers -----------------------------
  lv_obj_t *btn_next = lv_btn_create(scr_welcome);
  lv_obj_set_size(btn_next, UI_HD(280, UI_SX(200)), UI_HD(64, UI_SY(50)));
  lv_obj_align(btn_next, LV_ALIGN_BOTTOM_MID, 0, UI_HD(-28, UI_SY(-10)));
  lv_obj_set_style_bg_color(btn_next, lv_color_hex(UI_COL_CHOICE_BG), 0);
  lv_obj_set_style_bg_color(btn_next, lv_color_hex(UI_COL_CHOICE_BG_PRESSED),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_next, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(btn_next, 0, 0);
  lv_obj_set_style_border_width(btn_next, UI_SS(2), 0);
  lv_obj_set_style_border_color(btn_next, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_t *lbl_next = lv_label_create(btn_next);
  {
    char buf[24];
    copyT(buf, sizeof(buf), STR_BTN_NEXT);
    lv_label_set_text(lbl_next, buf);
  }
  lv_obj_set_style_text_color(lbl_next, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(lbl_next, UI_FONT_18, 0);
  lv_obj_center(lbl_next);
  lv_obj_add_event_cb(
      btn_next,
      [](lv_event_t *e) {
        // Both answers land together and the device restarts once. Picking
        // German used to restart on the spot, which meant the zone could only
        // ever be asked afterwards, on a device already running on the wrong
        // clock. Clamped anyway, and sized by its initializer: a language added
        // to the enum without a tag here stops the build instead of handing
        // logSDf a null pointer.
        static const char *const LANG_TAG[] = {"DE", "EN", "FR"};
        static_assert(sizeof(LANG_TAG) / sizeof(LANG_TAG[0]) == LANG_COUNT,
                      "LANG_TAG is out of step with enum Lang");
        const uint8_t lang = (wel_lang_sel >= 0 && wel_lang_sel < LANG_COUNT)
                                 ? (uint8_t)wel_lang_sel
                                 : (uint8_t)LANG_EN;
        if (wel_tz_sel >= 0 && (size_t)wel_tz_sel < TZ_COUNT) {
          timeZoneSet(TZ_LIST[wel_tz_sel].tz);
        }
        prefsPutUChar("lang", lang);
        prefsPutBool("lang_set", true);
        prefsPutBool("first_boot", true);
        prefsFlush(); // parked while LVGL dispatches; the restart comes next
        logSDf("Setup: language=%s zone=%s -> restart", LANG_TAG[lang],
               (wel_tz_sel >= 0 && (size_t)wel_tz_sel < TZ_COUNT)
                   ? TZ_LIST[wel_tz_sel].name
                   : "?");
        ESP.restart();
      },
      LV_EVENT_CLICKED, NULL);

  welRefresh();
}

void showFirstBootScreen() {
  logSD("SHOW: FirstBootScreen");
  logSD("UI: Screen -> FirstBoot");
  hideAllOverlays();
  if (!scr_first_boot)
    buildFirstBootScreen();
  lv_obj_clear_flag(scr_first_boot, LV_OBJ_FLAG_HIDDEN);
}

void buildFirstBootScreen() {
  logSD("BUILD: FirstBootScreen");
  releaseScreen(&scr_first_boot);
  scr_first_boot = lv_obj_create(lv_scr_act());
  lv_obj_set_size(scr_first_boot, DISPLAY_W_PX, DISPLAY_H_PX);
  lv_obj_set_pos(scr_first_boot, 0, 0);
  lv_obj_add_flag(scr_first_boot, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_style_radius(scr_first_boot, 0, 0);
  lv_obj_set_style_border_width(scr_first_boot, 0, 0);
  lv_obj_set_style_pad_all(scr_first_boot, 0, 0);
  lv_obj_clear_flag(scr_first_boot, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(scr_first_boot, lv_color_hex(UI_COL_GROUND), 0);

  lv_obj_t *lbl_logo = lv_label_create(scr_first_boot);
  lv_label_set_text(lbl_logo, "SpoolmanScale");
  lv_obj_set_style_text_color(lbl_logo, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(lbl_logo, UI_FONT_24, 0);
  lv_obj_align(lbl_logo, LV_ALIGN_TOP_MID, 0, UI_SY(32));

  lv_obj_t *lbl_title = lv_label_create(scr_first_boot);
  lv_label_set_text(lbl_title, T(STR_FIRSTBOOT_TITLE));
  lv_obj_set_style_text_color(lbl_title, lv_color_hex(UI_COL_INK), 0);
  lv_obj_set_style_text_font(lbl_title, UI_FONT_20, 0);
  lv_obj_align(lbl_title, LV_ALIGN_TOP_MID, 0, UI_SY(72));

  lv_obj_t *lbl_sub = lv_label_create(scr_first_boot);
  lv_label_set_text(lbl_sub, T(STR_FIRSTBOOT_SUB));
  lv_obj_set_style_text_color(lbl_sub, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(lbl_sub, UI_FONT_16, 0);
  lv_obj_set_style_text_align(lbl_sub, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(lbl_sub, LV_ALIGN_TOP_MID, 0, UI_SY(104));

  lv_obj_t *lbl_hint = lv_label_create(scr_first_boot);
  // No backendText() here: at this point no backend has been chosen, and the
  // text deliberately names both. Substituting would turn it into
  // "FilaMan/FilaMan" once a mode is stored.
  {
    char hb[128];
    copyT(hb, sizeof(hb), STR_FIRSTBOOT_HINT);
    lv_label_set_text(lbl_hint, hb);
  }
  lv_obj_set_style_text_color(lbl_hint, lv_color_hex(UI_COL_CAPTION), 0);
  lv_obj_set_style_text_font(lbl_hint, UI_FONT_14, 0);
  lv_obj_set_style_text_align(lbl_hint, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(lbl_hint, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(lbl_hint, UI_SX(420));
  lv_obj_align(lbl_hint, LV_ALIGN_TOP_MID, 0, UI_SY(138));

  if (strlen(cfg_wifi_ssid) > 0) {
    lv_obj_t *btn_cx = lv_btn_create(scr_first_boot);
    lv_obj_set_size(btn_cx, UI_SS(44), UI_SS(44));
    lv_obj_align(btn_cx, LV_ALIGN_TOP_RIGHT, UI_SX(-4), UI_SY(2));
    lv_obj_set_style_bg_color(btn_cx, lv_color_hex(UI_COL_BAD_BG), 0);
    lv_obj_set_style_bg_color(btn_cx, lv_color_hex(UI_COL_BAD_BG_PRESSED),
                              LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn_cx, UI_SS(8), 0);
    lv_obj_set_style_shadow_width(btn_cx, 0, 0);
    lv_obj_set_style_border_width(btn_cx, 0, 0);
    lv_obj_add_event_cb(
        btn_cx,
        [](lv_event_t *e) {
          logSD("BTN: Close -> Main");
          showMainScreen();
        },
        LV_EVENT_CLICKED, NULL);
    lv_obj_t *lbl_cx = lv_label_create(btn_cx);
    lv_label_set_text(lbl_cx, LV_SYMBOL_CLOSE);
    lv_obj_set_style_text_color(lbl_cx, lv_color_hex(UI_COL_BAD_TEXT), 0);
    lv_obj_set_style_text_font(lbl_cx, UI_FONT_18, 0);
    lv_obj_center(lbl_cx);
  }

  const int FB_BW = UI_HD(310, UI_SX(226));
  const int FB_BH = UI_HD(68, UI_SY(48));
  const int FB_GAP = UI_HD(24, UI_SX(4));
  const int FB_X0 = (DISPLAY_W_PX - 2 * FB_BW - FB_GAP) / 2;
  const int FB_BY = UI_HD(420, UI_SY(252));

  lv_obj_t *btn_start = lv_btn_create(scr_first_boot);
  lv_obj_set_size(btn_start, FB_BW, FB_BH);
  lv_obj_set_pos(btn_start, FB_X0, FB_BY);
  lv_obj_set_style_bg_color(btn_start, lv_color_hex(UI_COL_GO_BG), 0);
  lv_obj_set_style_bg_color(btn_start, lv_color_hex(UI_COL_GO_BG_PRESSED),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_start, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(btn_start, 0, 0);
  lv_obj_set_style_border_width(btn_start, UI_SS(1), 0);
  lv_obj_set_style_border_color(btn_start, lv_color_hex(UI_COL_GO_BG_PRESSED),
                                0);
  lv_obj_add_event_cb(
      btn_start,
      [](lv_event_t *e) {
        prefsPutBool("first_boot", false);
        cfg_first_boot = false;
        // A link the web flasher already brought up is shown with the choice to
        // keep or change it. A scan would drop it before the user decided.
        if (wifiManagerIsConnected())
          showWifiConnectedScreen();
        else
          showWifiSetupScreen();
      },
      LV_EVENT_CLICKED, NULL);
  lv_obj_t *lbl_start = lv_label_create(btn_start);
  lv_label_set_text(lbl_start, T(STR_FIRSTBOOT_BTN));
  lv_obj_set_style_text_color(lbl_start, lv_color_hex(UI_COL_OK_TEXT_2), 0);
  lv_obj_set_style_text_font(lbl_start, UI_FONT_16, 0);
  lv_obj_set_style_text_align(lbl_start, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(lbl_start, LV_ALIGN_CENTER, 0, 0);

  lv_obj_t *btn_skip = lv_btn_create(scr_first_boot);
  lv_obj_set_size(btn_skip, FB_BW, FB_BH);
  lv_obj_set_pos(btn_skip, FB_X0 + FB_BW + FB_GAP, FB_BY);
  lv_obj_set_style_bg_color(btn_skip, lv_color_hex(UI_COL_SURFACE), 0);
  lv_obj_set_style_bg_color(btn_skip, lv_color_hex(UI_COL_LINE_SOFT),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_skip, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(btn_skip, 0, 0);
  lv_obj_set_style_border_width(btn_skip, UI_SS(1), 0);
  lv_obj_set_style_border_color(btn_skip, lv_color_hex(UI_COL_LINE_SOFT), 0);
  lv_obj_add_event_cb(
      btn_skip, [](lv_event_t *e) { skip_setup_pending = true; },
      LV_EVENT_CLICKED, NULL);
  lv_obj_t *lbl_skip = lv_label_create(btn_skip);
  char skip_buf[32];
  copyT(skip_buf, sizeof(skip_buf), STR_BTN_SKIP_SETUP);
  lv_label_set_text(lbl_skip, skip_buf);
  lv_obj_set_style_text_color(lbl_skip, lv_color_hex(UI_COL_CAPTION), 0);
  lv_obj_set_style_text_font(lbl_skip, UI_FONT_14, 0);
  lv_obj_set_style_text_align(lbl_skip, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(lbl_skip, LV_ALIGN_CENTER, 0, 0);
}
