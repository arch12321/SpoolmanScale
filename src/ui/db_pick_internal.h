#pragma once

#include <lvgl.h>
#include <stdint.h>

#include "services/filament_db.h"
#include "ui/db_pick_screen_layout.h"

// Internal helpers and shared state between db_pick_screen.cpp and
// db_pick_widgets.cpp.

enum DbpStep : uint8_t {
  DBP_CLOSED = 0,
  DBP_MAKER,
  DBP_MATERIAL,
  DBP_LINE,
  DBP_FAMILY,
  DBP_ENTRIES
};

enum DbpNav : uint8_t {
  NAV_NONE = 0,
  NAV_OPEN,
  NAV_MAKER,
  NAV_MATERIAL,
  NAV_FAMILY,
  NAV_ENTRY,
  NAV_SIZE,
  NAV_SIZE_CANCEL,
  NAV_BACK,
  NAV_CLOSE,
  NAV_LETTER,
  NAV_LINE
};

namespace dbp {

extern lv_obj_t *s_scr;
extern lv_obj_t *s_title;
extern lv_obj_t *s_body;
extern lv_obj_t *s_strip;
extern lv_obj_t *s_letter_btn[DBP_LETTERS];

extern lv_style_t s_st_tile;
extern lv_style_t s_st_tile_pressed;
extern lv_style_t s_st_letter;
extern lv_style_t s_st_swatch;
extern lv_style_t s_st_text;
extern lv_style_t s_st_text_body;
extern lv_style_t s_st_text_soft;

void onNav(lv_event_t *e);
void *navData(DbpNav nav, int arg);

void initStyles();
void buildFrame();
lv_obj_t *makeBody(int y, int h);
lv_obj_t *newBody(int y, int h);
void setTitle(const char *text);
void caption(lv_obj_t *parent, const char *text);
void showMessage(const char *text);
lv_obj_t *tile(lv_obj_t *parent, int w, int h, DbpNav nav, int arg);
lv_obj_t *labelTile(lv_obj_t *parent, int w, int h, const char *text,
                    lv_style_t *look);
lv_obj_t *tileText(lv_obj_t *t, const char *text, lv_style_t *style,
                   lv_align_t align, int y);
lv_obj_t *swatch(lv_obj_t *parent, int w, int h, const FdbEntry &e);

} // namespace dbp
