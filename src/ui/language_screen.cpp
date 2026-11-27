#include "language_screen.h"
#include "navigation.h"

#include <Arduino.h>
#include <lvgl.h>

#include "app/deferred_actions.h"
#include "hardware/sd_logger.h"
#include "lang.h"
#include "reboot_popup.h"
#include "services/prefs_store.h"
#include "services/time_service.h"
#include "theme.h"

// The screen manages itself rather than living in app_state: it is created
// on demand and deleted by its own buttons. The pointer exists so the time
// zone screen can take its place without leaving it alive underneath.
static lv_obj_t *scr_language = nullptr;

// What a button picked, held until the restart is confirmed and written to
// NVS only then. The buttons used to save and set g_lang on the spot, so
// cancelling the restart left a half translated screen and the new language
// on the next boot anyway. Each button clears the other's pick: a cancelled
// choice must not ride along with the next one.
static int s_pick_lang = -1; // 0 DE, 1 EN, 2 FR, -1 untouched
static int s_pick_date = -1; // a DateFormat, -1 untouched

static void commitLanguageChoice() {
  if (s_pick_lang >= 0)
    prefsPutUChar("lang", (uint8_t)s_pick_lang);
  if (s_pick_date >= 0)
    prefsPutUChar("date_fmt", (uint8_t)s_pick_date);
  logSDf("Language: committed lang=%d date_fmt=%d", s_pick_lang, s_pick_date);
  s_pick_lang = s_pick_date = -1;
}

void hideLanguageScreen() {
  if (scr_language)
    lv_obj_add_flag(scr_language, LV_OBJ_FLAG_HIDDEN);
}

void closeLanguageScreen() {
  if (!scr_language)
    return;
  lv_obj_del_async(scr_language);
  scr_language = nullptr;
}

// One of the three date format buttons, side by side under their caption.
#define LANG_COL_W UI_HD(760, UI_SX(464))
#define LANG_COL_X ((DISPLAY_W_PX - LANG_COL_W) / 2)
#define LANG_GAP UI_HD(20, UI_SX(10))
#define DATE_BTN_W ((LANG_COL_W - 2 * LANG_GAP) / 3)
#define DATE_BTN_H UI_HD(68, UI_SY(52))
#define DATE_BTN_Y UI_HD(314, UI_SY(178))
static void dateFormatButton(lv_obj_t *scr, int x, DateFormat fmt,
                             StringID caption) {
  lv_obj_t *btn = lv_btn_create(scr);
  lv_obj_set_size(btn, DATE_BTN_W, DATE_BTN_H);
  lv_obj_set_pos(btn, x, DATE_BTN_Y);
  const bool active = (g_date_fmt == fmt);
  lv_obj_set_style_bg_color(
      btn, lv_color_hex(active ? UI_COL_CHOICE_BG : UI_COL_SURFACE), 0);
  lv_obj_set_style_radius(btn, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(btn, 0, 0);
  lv_obj_set_style_border_width(btn, UI_SS(2), 0);
  lv_obj_set_style_border_color(
      btn, lv_color_hex(active ? UI_COL_ACCENT : UI_COL_LINE), 0);
  lv_obj_t *lbl = lv_label_create(btn);
  lv_label_set_text(lbl, T(caption));
  lv_obj_set_style_text_color(
      lbl, lv_color_hex(active ? UI_COL_ACCENT : UI_COL_CAPTION), 0);
  lv_obj_set_style_text_font(lbl, UI_FONT_16, 0);
  lv_obj_center(lbl);
  lv_obj_add_event_cb(
      btn,
      [](lv_event_t *e) {
        s_pick_date = (int)(intptr_t)lv_event_get_user_data(e);
        s_pick_lang = -1;
        showRebootPopup(commitLanguageChoice);
      },
      LV_EVENT_CLICKED, (void *)(intptr_t)fmt);
}

void showLanguageScreen() {
  logSD("SHOW: LanguageScreen");
  logSD("UI: Screen -> Language");
  closeLanguageScreen();
  s_pick_lang = s_pick_date = -1;
  lv_obj_t *scr = lv_obj_create(lv_scr_act());
  scr_language = scr;
  // Whoever deletes it, the pointer stops pointing at it. The back and close
  // buttons below delete the screen directly, so clearing the pointer in one
  // place beats remembering it in three.
  //
  // Only when it is still this object. closeLanguageScreen() deletes
  // asynchronously, so opening the screen twice in quick succession builds the
  // replacement before the old one is destroyed - and an unconditional clear
  // would then null the pointer to the screen that is now up.
  lv_obj_add_event_cb(
      scr,
      [](lv_event_t *e) {
        if (scr_language == lv_event_get_target(e))
          scr_language = nullptr;
      },
      LV_EVENT_DELETE, NULL);
  lv_obj_set_size(scr, DISPLAY_W_PX, DISPLAY_H_PX);
  lv_obj_set_pos(scr, 0, 0);
  lv_obj_set_style_bg_color(scr, lv_color_hex(UI_COL_GROUND), 0);
  lv_obj_set_style_border_width(scr, 0, 0);
  lv_obj_set_style_radius(scr, 0, 0);
  lv_obj_set_style_pad_all(scr, 0, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *btn_back = lv_btn_create(scr);
  lv_obj_set_size(btn_back, UI_HD(46, UI_SS(44)), UI_HD(46, UI_SS(44)));
  lv_obj_set_pos(btn_back, UI_HD(16, UI_SX(4)), UI_HD(10, UI_SY(2)));
  lv_obj_set_style_bg_color(btn_back, lv_color_hex(UI_COL_SURFACE), 0);
  lv_obj_set_style_bg_color(btn_back, lv_color_hex(UI_COL_PRESS_FILL),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_back, UI_RADIUS_BTN, 0);
  lv_obj_set_style_shadow_width(btn_back, 0, 0);
  lv_obj_set_style_border_width(btn_back, 0, 0);
  lv_obj_t *lbl_bk = lv_label_create(btn_back);
  lv_label_set_text(lbl_bk, LV_SYMBOL_LEFT);
  lv_obj_set_style_text_color(lbl_bk, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(lbl_bk, UI_FONT_18, 0);
  lv_obj_center(lbl_bk);
  lv_obj_add_event_cb(
      btn_back,
      [](lv_event_t *e) {
        closeLanguageScreen(); // asynchronous: this button sits on it
      },
      LV_EVENT_CLICKED, NULL);

  lv_obj_t *hdr = lv_label_create(scr);
  lv_label_set_text(hdr, T(STR_LANG_SCREEN_TITLE));
  lv_obj_set_style_text_color(hdr, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(hdr, UI_FONT_18, 0);
  lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, UI_HD(16, UI_SY(12)));

  lv_obj_t *btn_x = lv_btn_create(scr);
  lv_obj_set_size(btn_x, UI_HD(46, UI_SS(44)), UI_HD(46, UI_SS(44)));
  lv_obj_align(btn_x, LV_ALIGN_TOP_RIGHT, UI_HD(-16, UI_SX(-4)),
               UI_HD(10, UI_SY(2)));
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
        closeLanguageScreen();
        showMainScreen();
      },
      LV_EVENT_CLICKED, NULL);

  lv_obj_t *hint = lv_label_create(scr);
  lv_label_set_text(hint, T(STR_LANG_HINT));
  lv_obj_set_style_text_color(hint, lv_color_hex(UI_COL_INK_FAINT), 0);
  lv_obj_set_style_text_font(hint, UI_FONT_12, 0);
  lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(hint, LANG_COL_W);
  lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, UI_HD(84, UI_SY(52)));

  const int LB_W = DATE_BTN_W, LB_H = UI_HD(68, UI_SY(52)),
            LB_Y0 = UI_HD(154, UI_SY(90));
  const int LB_X_DE = LANG_COL_X;
  const int LB_X_EN = LANG_COL_X + DATE_BTN_W + LANG_GAP;
  const int LB_X_FR = LANG_COL_X + 2 * (DATE_BTN_W + LANG_GAP);

  lv_obj_t *btn_de = lv_btn_create(scr);
  lv_obj_set_size(btn_de, LB_W, LB_H);
  lv_obj_set_pos(btn_de, LB_X_DE, LB_Y0);
  bool de_active = (g_lang == LANG_DE);
  lv_obj_set_style_bg_color(
      btn_de, lv_color_hex(de_active ? UI_COL_CHOICE_BG : UI_COL_SURFACE), 0);
  lv_obj_set_style_radius(btn_de, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(btn_de, 0, 0);
  lv_obj_set_style_border_width(btn_de, UI_SS(2), 0);
  lv_obj_set_style_border_color(
      btn_de, lv_color_hex(de_active ? UI_COL_ACCENT : UI_COL_LINE), 0);
  lv_obj_t *lbl_de = lv_label_create(btn_de);
  lv_label_set_text(lbl_de, "Deutsch");
  lv_obj_set_style_text_color(
      lbl_de, lv_color_hex(de_active ? UI_COL_ACCENT : UI_COL_CAPTION), 0);
  lv_obj_set_style_text_font(lbl_de, UI_FONT_16, 0);
  lv_obj_center(lbl_de);
  lv_obj_add_event_cb(
      btn_de,
      [](lv_event_t *e) {
        s_pick_lang = 0;
        s_pick_date = -1;
        Serial.println("Language: German -> Reboot");
        showRebootPopup(commitLanguageChoice);
      },
      LV_EVENT_CLICKED, NULL);

  lv_obj_t *btn_en = lv_btn_create(scr);
  lv_obj_set_size(btn_en, LB_W, LB_H);
  lv_obj_set_pos(btn_en, LB_X_EN, LB_Y0);
  bool en_active = (g_lang == LANG_EN);
  lv_obj_set_style_bg_color(
      btn_en, lv_color_hex(en_active ? UI_COL_CHOICE_BG : UI_COL_SURFACE), 0);
  lv_obj_set_style_radius(btn_en, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(btn_en, 0, 0);
  lv_obj_set_style_border_width(btn_en, UI_SS(2), 0);
  lv_obj_set_style_border_color(
      btn_en, lv_color_hex(en_active ? UI_COL_ACCENT : UI_COL_LINE), 0);
  lv_obj_t *lbl_en = lv_label_create(btn_en);
  lv_label_set_text(lbl_en, "English");
  lv_obj_set_style_text_color(
      lbl_en, lv_color_hex(en_active ? UI_COL_ACCENT : UI_COL_CAPTION), 0);
  lv_obj_set_style_text_font(lbl_en, UI_FONT_16, 0);
  lv_obj_center(lbl_en);
  lv_obj_add_event_cb(
      btn_en,
      [](lv_event_t *e) {
        s_pick_lang = 1;
        s_pick_date = -1;
        Serial.println("Language: English -> Reboot");
        showRebootPopup(commitLanguageChoice);
      },
      LV_EVENT_CLICKED, NULL);

  // The cedilla comes from the Latin-1 supplement reached through the font's
  // fallback, so this label needs src/fonts/lv_font_fr_supp_16.c to be present.
  lv_obj_t *btn_fr = lv_btn_create(scr);
  lv_obj_set_size(btn_fr, LB_W, LB_H);
  lv_obj_set_pos(btn_fr, LB_X_FR, LB_Y0);
  bool fr_active = (g_lang == LANG_FR);
  lv_obj_set_style_bg_color(
      btn_fr, lv_color_hex(fr_active ? UI_COL_CHOICE_BG : UI_COL_SURFACE), 0);
  lv_obj_set_style_radius(btn_fr, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(btn_fr, 0, 0);
  lv_obj_set_style_border_width(btn_fr, UI_SS(2), 0);
  lv_obj_set_style_border_color(
      btn_fr, lv_color_hex(fr_active ? UI_COL_ACCENT : UI_COL_LINE), 0);
  lv_obj_t *lbl_fr = lv_label_create(btn_fr);
  lv_label_set_text(lbl_fr, "Français");
  lv_obj_set_style_text_color(
      lbl_fr, lv_color_hex(fr_active ? UI_COL_ACCENT : UI_COL_CAPTION), 0);
  lv_obj_set_style_text_font(lbl_fr, UI_FONT_16, 0);
  lv_obj_center(lbl_fr);
  lv_obj_add_event_cb(
      btn_fr,
      [](lv_event_t *e) {
        s_pick_lang = 2;
        s_pick_date = -1;
        Serial.println("Language: French -> Reboot");
        showRebootPopup(commitLanguageChoice);
      },
      LV_EVENT_CLICKED, NULL);

  lv_obj_t *lbl_date = lv_label_create(scr);
  lv_label_set_text(lbl_date, T(STR_DATE_FMT_LABEL));
  lv_obj_set_style_text_color(lbl_date, lv_color_hex(UI_COL_INK_2), 0);
  lv_obj_set_style_text_font(lbl_date, UI_FONT_14, 0);
  lv_obj_set_pos(lbl_date, LANG_COL_X + UI_HD(4, UI_SX(4)),
                 UI_HD(278, UI_SY(158)));

  dateFormatButton(scr, LB_X_DE, DATE_FMT_DMY, STR_DATE_FMT_DMY);
  dateFormatButton(scr, LB_X_EN, DATE_FMT_ISO, STR_DATE_FMT_ISO);
  dateFormatButton(scr, LB_X_FR, DATE_FMT_US, STR_DATE_FMT_US);

  // Time zone. A row rather than a pair of buttons, because there are too many
  // of them: the button carries the current zone so the setting can be read
  // without opening the picker.
  //
  // The hint that used to sit here was a second copy of the one at the top of
  // the screen, word for word.
  lv_obj_t *lbl_tz = lv_label_create(scr);
  {
    char buf[32];
    copyT(buf, sizeof(buf), STR_TZ_TITLE);
    lv_label_set_text(lbl_tz, buf);
  }
  lv_obj_set_style_text_color(lbl_tz, lv_color_hex(UI_COL_INK_2), 0);
  lv_obj_set_style_text_font(lbl_tz, UI_FONT_14, 0);
  lv_obj_set_pos(lbl_tz, LANG_COL_X + UI_HD(4, UI_SX(4)),
                 UI_HD(414, UI_SY(238)));

  lv_obj_t *btn_tz = lv_btn_create(scr);
  lv_obj_set_size(btn_tz, LANG_COL_W, UI_HD(64, UI_SY(44)));
  lv_obj_set_pos(btn_tz, LANG_COL_X, UI_HD(448, UI_SY(258)));
  lv_obj_set_style_bg_color(btn_tz, lv_color_hex(UI_COL_ROW), 0);
  lv_obj_set_style_bg_color(btn_tz, lv_color_hex(UI_COL_ROW_PRESS_FILL),
                            LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn_tz, UI_RADIUS_ROW, 0);
  lv_obj_set_style_shadow_width(btn_tz, 0, 0);
  lv_obj_set_style_border_width(btn_tz, UI_SS(1), 0);
  lv_obj_set_style_border_color(btn_tz, lv_color_hex(UI_COL_ROW_PRESSED), 0);

  lv_obj_t *lbl_tz_val = lv_label_create(btn_tz);
  {
    char buf[48];
    strncpy(buf, timeZoneName(), sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    lv_label_set_text(lbl_tz_val, buf);
  }
  lv_obj_set_style_text_color(lbl_tz_val, lv_color_hex(UI_COL_INK), 0);
  lv_obj_set_style_text_font(lbl_tz_val, UI_FONT_16, 0);
  lv_obj_align(lbl_tz_val, LV_ALIGN_LEFT_MID, UI_SX(14), 0);

  lv_obj_t *lbl_tz_arr = lv_label_create(btn_tz);
  lv_label_set_text(lbl_tz_arr, LV_SYMBOL_RIGHT);
  lv_obj_set_style_text_color(lbl_tz_arr, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_set_style_text_font(lbl_tz_arr, UI_FONT_16, 0);
  lv_obj_align(lbl_tz_arr, LV_ALIGN_RIGHT_MID, UI_SX(-14), 0);

  // No reboot popup: unlike the language and the date format above, a zone
  // takes effect on the next localtime_r().
  lv_obj_add_event_cb(
      btn_tz,
      [](lv_event_t *e) {
        logSD("BTN: Language -> Time zone");
        show_timezone_pending = true;
      },
      LV_EVENT_CLICKED, NULL);
}
