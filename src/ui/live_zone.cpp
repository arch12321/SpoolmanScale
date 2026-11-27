#include "live_zone.h"
#include "app/app_state.h"
#include "hardware/scale_state.h"
#include "lang.h"
#include "theme.h"

#include <lvgl.h>

namespace {

lv_obj_t *caption(StringID id, lv_coord_t x, lv_coord_t y) {
  lv_obj_t *l = lv_label_create(lv_scr_act());
  lv_label_set_text(l, T(id));
  lv_obj_set_style_text_color(l, lv_color_hex(UI_COL_CAPTION), 0);
  lv_obj_set_style_text_font(l, UI_FONT_12, 0);
  lv_obj_set_pos(l, x, y);
  return l;
}

lv_obj_t *value(lv_coord_t x, lv_coord_t y, const lv_font_t *font,
                uint32_t color) {
  lv_obj_t *l = lv_label_create(lv_scr_act());
  lv_label_set_text(l, "");
  lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_pos(l, x, y);
  return l;
}

// Four lines in 79 px: netto and its diff on the first, the total on the
// second, the netto without the bag and its own diff on the third.
void buildWithBag() {
#if UI_IS_HD
  caption(STR_LBL_SCALE_SPOOL_CAP, 486, 356);
  lbl_scale_weight = value(486, 382, UI_FONT_20, UI_COL_WARN);
  caption(STR_LBL_DIFF_CAP, 698, 356);
  lbl_raw_info = value(698, 386, UI_FONT_16, UI_COL_CAPTION);
  caption(STR_LBL_TOTAL_CAP, 486, 424);
  lbl_spoolman_dried = value(606, 424, UI_FONT_14, UI_COL_VALUE_BLUE);
  caption(STR_LBL_WO_BAG_CAP, 486, 456);
  lbl_keys = value(606, 456, UI_FONT_14, UI_COL_WARN);
  lbl_bag_sm_diff = value(698, 454, UI_FONT_16, UI_COL_CAPTION);
#else
  caption(STR_LBL_SCALE_SPOOL_CAP, UI_SX(218), UI_SY(189));
  lbl_scale_weight = value(UI_SX(218), UI_SY(201), UI_FONT_20, UI_COL_WARN);
  caption(STR_LBL_DIFF_CAP, UI_SX(344), UI_SY(189));
  lbl_raw_info = value(UI_SX(344), UI_SY(205), UI_FONT_16, UI_COL_CAPTION);
  caption(STR_LBL_TOTAL_CAP, UI_SX(218), UI_SY(225));
  lbl_spoolman_dried =
      value(UI_SX(286), UI_SY(225), UI_FONT_14, UI_COL_VALUE_BLUE);
  caption(STR_LBL_WO_BAG_CAP, UI_SX(218), UI_SY(243));
  lbl_keys = value(UI_SX(286), UI_SY(243), UI_FONT_14, UI_COL_WARN);
  lbl_bag_sm_diff = value(UI_SX(344), UI_SY(241), UI_FONT_16, UI_COL_CAPTION);
#endif
  lbl_spool_tare = nullptr;
}

// Without a bag the third line would repeat the first, so there are two,
// the room goes into the numbers, and the right column gets the spool
// weight the netto subtracts: total minus spool is what the big number
// shows, and here the whole sum is on the screen.
void buildBare() {
#if UI_IS_HD
  caption(STR_LBL_SCALE_SPOOL_CAP, 486, 356);
  lbl_scale_weight = value(486, 382, UI_FONT_24, UI_COL_WARN);
  caption(STR_LBL_DIFF_CAP, 698, 356);
  lbl_raw_info = value(698, 384, UI_FONT_20, UI_COL_CAPTION);
  caption(STR_LBL_TOTAL_CAP, 486, 454);
  lbl_spoolman_dried = value(606, 452, UI_FONT_16, UI_COL_VALUE_BLUE);
  caption(STR_LBL_SPOOL_TARE_CAP, 698, 426);
  lbl_spool_tare = value(698, 452, UI_FONT_16, UI_COL_INK_2);
#else
  caption(STR_LBL_SCALE_SPOOL_CAP, UI_SX(218), UI_SY(189));
  lbl_scale_weight = value(UI_SX(218), UI_SY(203), UI_FONT_24, UI_COL_WARN);
  caption(STR_LBL_DIFF_CAP, UI_SX(344), UI_SY(189));
  lbl_raw_info = value(UI_SX(344), UI_SY(205), UI_FONT_20, UI_COL_CAPTION);
  caption(STR_LBL_TOTAL_CAP, UI_SX(218), UI_SY(243));
  lbl_spoolman_dried =
      value(UI_SX(286), UI_SY(241), UI_FONT_16, UI_COL_VALUE_BLUE);
  caption(STR_LBL_SPOOL_TARE_CAP, UI_SX(344), UI_SY(229));
  lbl_spool_tare = value(UI_SX(344), UI_SY(243), UI_FONT_16, UI_COL_INK_2);
#endif
  lbl_keys = nullptr;
  lbl_bag_sm_diff = nullptr;
}

} // namespace

void buildLiveZone() {
  if (bagInUse())
    buildWithBag();
  else
    buildBare();
  lv_label_set_text(lbl_scale_weight, scale_ready ? "0 g" : "---");
}
