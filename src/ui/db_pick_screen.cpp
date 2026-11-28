#include "ui/db_pick_screen.h"

#include <Arduino.h>
#include <lvgl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// backend_api.h brings ArduinoJson, whose templates have a parameter T:
// before lang.h, which defines T().
#include "app/app_state.h"
#include "hardware/sd_logger.h"
#include "services/backend_api.h"
#include "services/filament_db.h"
#include "ui/db_pick_core_popup.h"
#include "ui/db_pick_internal.h"
#include "ui/link_wait_card.h"
#include "ui/spool_flow.h"
#include "ui/spool_flow_internal.h"
#include "ui/tag_create_popup.h"
#include "ui/theme.h"
#include "ui/ui_common.h"

#include "lang.h"

namespace dbp {
lv_obj_t *s_scr = nullptr;
lv_obj_t *s_title = nullptr;
lv_obj_t *s_body = nullptr;
lv_obj_t *s_strip = nullptr; // the letters, on the maker step only
lv_obj_t *s_letter_btn[DBP_LETTERS];
} // namespace dbp

using namespace dbp;

static lv_obj_t *s_size = nullptr; // the size question, over the list
static DbpStep s_step = DBP_CLOSED;
static int s_maker = -1;
static char s_material[17] = "";
static int s_family = -1; // -1: every family
static bool s_family_step = false;
// The product lines of the list: the first entry of each and its names.
static int16_t s_line_first[DBP_LINES_MAX];
static uint16_t s_line_count[DBP_LINES_MAX];
static uint16_t s_line_rest = 0; // the entries past the cap, only under "All"
static int s_line_n = 0;
static int s_line = -1; // -1: every line
static bool s_line_step = false;
// The letter whose makers are shown, on a long maker list; -1: none yet.
static int s_letter = -1;
// The load the screen waits for, and one that could not start yet.
static FdbJob s_wait = FDB_JOB_NONE;
static FdbJob s_want = FDB_JOB_NONE;
static uint32_t s_want_ms =
    0; // when s_want was refused while idle, 0 for never
static DbpNav s_nav = NAV_NONE;
static int s_nav_arg = 0;
static lv_obj_t *s_letter_target[DBP_LETTERS];

static const int FAMILY_TEXT[CF_COUNT] = {
    STR_DBPICK_FAM_RED,   STR_DBPICK_FAM_ORANGE, STR_DBPICK_FAM_YELLOW,
    STR_DBPICK_FAM_GREEN, STR_DBPICK_FAM_BLUE,   STR_DBPICK_FAM_PURPLE,
    STR_DBPICK_FAM_PINK,  STR_DBPICK_FAM_BROWN,  STR_DBPICK_FAM_BLACK,
    STR_DBPICK_FAM_GREY,  STR_DBPICK_FAM_WHITE,  STR_DBPICK_FAM_MULTI,
    STR_DBPICK_FAM_CLEAR};

lv_obj_t *dbPickScreen() { return s_scr; }

bool dbPickOffered() {
  return strlen(g_tag.tray_uuid) != 32 && link_tag_uid[0] && fdbOffered();
}

// ------------------------------------------------------------
//  Taps: parked for the loop
// ------------------------------------------------------------

static void park(DbpNav nav, int arg) {
  s_nav = nav;
  s_nav_arg = arg;
}

namespace dbp {
void onNav(lv_event_t *e) {
  const intptr_t v = (intptr_t)lv_event_get_user_data(e);
  park((DbpNav)(v >> 16), (int)(v & 0xFFFF));
}

void *navData(DbpNav nav, int arg) {
  return (void *)(intptr_t)(((intptr_t)nav << 16) | (arg & 0xFFFF));
}
} // namespace dbp

void dbPickEntryTap(lv_event_t *) {
  logSD("BTN: New from database");
  park(NAV_OPEN, 0);
}

// ------------------------------------------------------------
//  Step 1: the maker
// ------------------------------------------------------------

// 0 for a name that starts with a digit or a sign, as "3D-Fuel": those sort
// first. Then A-Z as 1-26.
static int letterOf(const char *name) {
  const char c = name[0];
  if (c >= 'a' && c <= 'z')
    return 1 + c - 'a';
  if (c >= 'A' && c <= 'Z')
    return 1 + c - 'A';
  return 0;
}

static void onLetter(lv_event_t *e) {
  lv_obj_t *target = (lv_obj_t *)lv_event_get_user_data(e);
  if (!target)
    return;
  // To the top of the list rather than just into view, so the letter's first
  // maker leads the rows under the strip. Scrolling moves nothing that holds
  // this button: allowed right here.
  lv_obj_scroll_to_y(lv_obj_get_parent(target), lv_obj_get_y(target),
                     LV_ANIM_ON);
}

// A long list: a letter shows its makers. Every letter that leads one.
static bool filterMakers() { return fdbMakerCount() >= DBP_MAKER_FILTER_MIN; }

static void lettersInUse(bool used[DBP_LETTERS]) {
  memset(used, 0, sizeof(bool) * DBP_LETTERS);
  for (int i = 0; i < fdbMakerCount(); i++)
    used[letterOf(fdbMaker(i)->name)] = true;
}

// The letter whose makers are shown has a frame.
static void markLetter() {
  for (int i = 0; i < DBP_LETTERS; i++) {
    if (!s_letter_btn[i])
      continue;
    lv_obj_set_style_border_width(s_letter_btn[i], i == s_letter ? UI_SS(2) : 0,
                                  0);
    lv_obj_set_style_border_color(s_letter_btn[i], lv_color_hex(UI_COL_ACCENT),
                                  0);
  }
}

static void letterStrip() {
  bool used[DBP_LETTERS];
  const bool filter = filterMakers();
  if (filter)
    lettersInUse(used);
  lv_obj_t *strip = lv_obj_create(s_scr);
  s_strip = strip;
  lv_obj_set_size(strip, DBP_BODY_W, DBP_LETTER_H);
  lv_obj_set_pos(strip, (LV_HOR_RES - DBP_BODY_W) / 2, DBP_BODY_Y);
  lv_obj_set_style_bg_opa(strip, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(strip, 0, 0);
  lv_obj_set_style_pad_all(strip, 0, 0);
  lv_obj_set_style_pad_column(strip, UI_SX(2), 0);
  lv_obj_set_flex_flow(strip, LV_FLEX_FLOW_ROW);
  lv_obj_set_scroll_dir(strip, LV_DIR_HOR);
  lv_obj_set_scrollbar_mode(strip, LV_SCROLLBAR_MODE_OFF);
  for (int i = 0; i < DBP_LETTERS; i++) {
    if (filter ? !used[i] : !s_letter_target[i])
      continue;
    char text[2] = {i == 0 ? '#' : (char)('A' + i - 1), '\0'};
    lv_obj_t *b = labelTile(strip, DBP_LETTER_W, DBP_LETTER_H - UI_SY(4), text,
                            &s_st_letter);
    s_letter_btn[i] = b;
    if (filter)
      lv_obj_add_event_cb(b, onNav, LV_EVENT_CLICKED, navData(NAV_LETTER, i));
    else
      lv_obj_add_event_cb(b, onLetter, LV_EVENT_CLICKED, s_letter_target[i]);
  }
  markLetter();
}

static lv_obj_t *makerTile(lv_obj_t *body, int i, bool owned) {
  lv_obj_t *t =
      labelTile(body, DBP_TILE_W, DBP_TILE_H, fdbMaker(i)->name, &s_st_tile);
  if (owned)
    lv_obj_set_style_border_color(t, lv_color_hex(UI_COL_ACCENT), 0);
  lv_obj_add_event_cb(t, onNav, LV_EVENT_CLICKED, navData(NAV_MAKER, i));
  return t;
}

// The makers of the inventory, or the rest: each maker once, so the pool
// holds one tile per maker and not two for the ones used most.
static void addMakers(lv_obj_t *body, bool owned) {
  for (int i = 0; i < fdbMakerCount(); i++) {
    const FdbMaker *m = fdbMaker(i);
    if (m->owned != owned)
      continue;
    if (!lvPoolHasRoomForRow()) {
      logSDf("DbPick: LVGL pool low, makers cut at %d", i);
      return;
    }
    lv_obj_t *t = makerTile(body, i, owned);
    if (owned)
      continue;
    const int letter = letterOf(m->name);
    if (!s_letter_target[letter])
      s_letter_target[letter] = t;
  }
}

static bool anyOwned() {
  for (int i = 0; i < fdbMakerCount(); i++)
    if (fdbMaker(i)->owned)
      return true;
  return false;
}

// Every maker: the inventory's on top, the rest A-Z.
static void fillAllMakers(lv_obj_t *body) {
  if (anyOwned()) {
    caption(body, T(STR_DBPICK_OWNED));
    addMakers(body, true);
    caption(body, T(STR_DBPICK_OTHER_MAKERS));
  }
  addMakers(body, false);
  caption(body, T(STR_DBPICK_NOT_LISTED));
}

// A long list: the inventory's makers until a letter is tapped, then that
// letter's, the inventory's among them.
static void fillFilteredMakers(lv_obj_t *body) {
  if (s_letter < 0) {
    if (anyOwned()) {
      caption(body, T(STR_DBPICK_OWNED));
      addMakers(body, true);
    }
    caption(body, T(STR_DBPICK_PICK_LETTER));
    return;
  }
  for (int i = 0; i < fdbMakerCount(); i++) {
    const FdbMaker *m = fdbMaker(i);
    if (letterOf(m->name) != s_letter)
      continue;
    if (!lvPoolHasRoomForRow()) {
      logSDf("DbPick: LVGL pool low, makers cut at %d", i);
      break;
    }
    makerTile(body, i, m->owned);
  }
  caption(body, T(STR_DBPICK_NOT_LISTED));
}

static void showMakers() {
  s_step = DBP_MAKER;
  setTitle(T(STR_DBPICK_MAKER_TITLE));
  if (fdbMakerCount() == 0) {
    showMessage(T(STR_DBPICK_EMPTY));
    return;
  }
  memset(s_letter_target, 0, sizeof(s_letter_target));
  lv_obj_t *body =
      newBody(DBP_BODY_Y + DBP_LETTER_H, DBP_BODY_H - DBP_LETTER_H);
  logLvMem("dbpick-makers/pre", 0);
  if (filterMakers())
    fillFilteredMakers(body);
  else
    fillAllMakers(body);
  logLvMem("dbpick-makers/post", fdbMakerCount());
  letterStrip();
}

// A letter tapped on a long list: its makers in place of the others, the
// letters stay.
static void showLetter(int letter) {
  s_letter = letter;
  if (s_body)
    lv_obj_del(s_body);
  fillFilteredMakers(
      makeBody(DBP_BODY_Y + DBP_LETTER_H, DBP_BODY_H - DBP_LETTER_H));
  markLetter();
  logLvMem("dbpick-letter", letter);
}

// ------------------------------------------------------------
//  Step 2: the material
// ------------------------------------------------------------

static void showMaterials() {
  s_step = DBP_MATERIAL;
  const FdbMaker *m = fdbMaker(s_maker);
  if (!m)
    return;
  setTitle(m->name);
  uint16_t pairs[FDB_PAIRS_MAX];
  const int n = fdbPairsOf(s_maker, pairs, FDB_PAIRS_MAX);
  if (n == 0) {
    showMessage(T(STR_DBPICK_EMPTY));
    return;
  }
  lv_obj_t *body = newBody(DBP_BODY_Y, DBP_BODY_H);
  caption(body, T(STR_MAT_TITLE));
  for (int i = 0; i < n; i++) {
    if (!lvPoolHasRoomForRow()) {
      logSDf("DbPick: LVGL pool low, materials cut at %d", i);
      break;
    }
    const FdbPair *p = fdbPair(pairs[i]);
    lv_obj_t *t =
        tile(body, DBP_TILE_W, DBP_MAT_TILE_H, NAV_MATERIAL, pairs[i]);
    tileText(t, p->material, &s_st_text_body, LV_ALIGN_TOP_MID, 0);
    char count[8];
    snprintf(count, sizeof(count), "%u", (unsigned)p->count);
    tileText(t, count, &s_st_text_soft, LV_ALIGN_BOTTOM_MID, 0);
  }
}

// Entries come sorted by name, then weight: one name, its sizes after it.
static int sizesFrom(int first) {
  const FdbEntry *e = fdbEntry(first);
  int n = 1;
  while (fdbEntry(first + n) && strcmp(fdbEntry(first + n)->name, e->name) == 0)
    n++;
  return n;
}

static bool inLine(const FdbEntry &e) {
  return s_line < 0 ||
         strcmp(e.line, fdbEntry(s_line_first[s_line])->line) == 0;
}

static bool inFamily(const FdbEntry &e) {
  return inLine(e) && (s_family < 0 || e.family == s_family);
}

// "SUNLU PLA", with the line once one is picked: "SUNLU PLA Matte".
static void listTitle(char *out, size_t out_size) {
  char line[32] = "";
  if (s_line >= 0)
    fdbLineName(*fdbEntry(s_line_first[s_line]), T(STR_DBPICK_LINE_OTHER), line,
                sizeof(line));
  snprintf(out, out_size, "%s %s%s%s", fdbMaker(s_maker)->name, s_material,
           line[0] ? " " : "", line);
}

// ------------------------------------------------------------
//  Step 3: the product line, where the database names them
// ------------------------------------------------------------

static int findLine(const char *line) {
  for (int k = 0; k < s_line_n; k++)
    if (strcmp(fdbEntry(s_line_first[k])->line, line) == 0)
      return k;
  return -1;
}

// The lines of the list with their names, most first. A list past
// DBP_LINES_MAX lines keeps the rest under "All".
static void countLines() {
  s_line_n = 0;
  s_line_rest = 0;
  for (int i = 0; i < fdbEntryCount(); i += sizesFrom(i)) {
    int k = findLine(fdbEntry(i)->line);
    if (k < 0 && s_line_n < DBP_LINES_MAX) {
      k = s_line_n++;
      s_line_first[k] = (int16_t)i;
      s_line_count[k] = 0;
    }
    if (k >= 0)
      s_line_count[k]++;
    else
      s_line_rest++;
  }
  for (int a = 1; a < s_line_n; a++) {
    for (int b = a; b > 0 && s_line_count[b - 1] < s_line_count[b]; b--) {
      const int16_t f = s_line_first[b];
      s_line_first[b] = s_line_first[b - 1];
      s_line_first[b - 1] = f;
      const uint16_t c = s_line_count[b];
      s_line_count[b] = s_line_count[b - 1];
      s_line_count[b - 1] = c;
    }
  }
}

static void showLines() {
  s_step = DBP_LINE;
  s_line = -1;
  char title[64];
  listTitle(title, sizeof(title));
  setTitle(title);
  lv_obj_t *body = newBody(DBP_BODY_Y, DBP_BODY_H);
  caption(body, T(STR_DBPICK_LINE_TITLE));
  int total = s_line_rest;
  for (int k = 0; k < s_line_n; k++) {
    total += s_line_count[k];
    if (!lvPoolHasRoomForRow()) {
      logSDf("DbPick: LVGL pool low, lines cut at %d", k);
      break;
    }
    lv_obj_t *t = tile(body, DBP_TILE_W, DBP_MAT_TILE_H, NAV_LINE, k);
    char text[32];
    fdbLineName(*fdbEntry(s_line_first[k]), T(STR_DBPICK_LINE_OTHER), text,
                sizeof(text));
    // A product without a line is the material itself: BamBuddy's "PLA"
    // next to its "PLA Matte".
    if (!text[0])
      snprintf(text, sizeof(text), "%s", s_material);
    // The smaller font: "High Speed Matte" fits a tile in it.
    tileText(t, text, &s_st_text, LV_ALIGN_TOP_MID, DBP_GAP);
    snprintf(text, sizeof(text), "%u", (unsigned)s_line_count[k]);
    tileText(t, text, &s_st_text_soft, LV_ALIGN_BOTTOM_MID, 0);
  }
  lv_obj_t *all =
      tile(body, DBP_TILE_W, DBP_MAT_TILE_H, NAV_LINE, DBP_LINES_MAX);
  char text[24];
  snprintf(text, sizeof(text), T(STR_DBPICK_ALL), total);
  tileText(all, text, &s_st_text, LV_ALIGN_CENTER, 0);
}

// ------------------------------------------------------------
//  Step 4: the colour family, where the list is long
// ------------------------------------------------------------

// Names per family, and for each the entry that paints its tile: the most
// typical of its colours.
static int countNames(int counts[CF_COUNT], int typical[CF_COUNT]) {
  int total = 0, best[CF_COUNT];
  for (int f = 0; f < CF_COUNT; f++) {
    counts[f] = 0;
    typical[f] = -1;
    best[f] = -1;
  }
  for (int i = 0; i < fdbEntryCount(); i += sizesFrom(i)) {
    const FdbEntry *e = fdbEntry(i);
    if (!inLine(*e))
      continue;
    const int f = e->family;
    const int score = colorFamilyTypicality(e->hex[0], (ColorFamily)f);
    if (score > best[f]) {
      best[f] = score;
      typical[f] = i;
    }
    counts[f]++;
    total++;
  }
  return total;
}

// The strip shows a real filament of the list, not a made-up colour for the
// family: the most typical one (countNames()).
static void familyTile(lv_obj_t *body, int family, int count, int first) {
  lv_obj_t *t = tile(body, DBP_FAM_TILE_W, DBP_FAM_TILE_H, NAV_FAMILY, family);
  lv_obj_t *sw = swatch(t, DBP_FAM_TILE_W - 2 * DBP_GAP - UI_SS(2),
                        DBP_FAM_STRIP_H, *fdbEntry(first));
  lv_obj_align(sw, LV_ALIGN_TOP_MID, 0, 0);
  tileText(t, T(FAMILY_TEXT[family]), &s_st_text, LV_ALIGN_TOP_MID,
           DBP_FAM_STRIP_H + UI_SY(2));
  char text[8];
  snprintf(text, sizeof(text), "%d", count);
  tileText(t, text, &s_st_text_soft, LV_ALIGN_BOTTOM_MID, 0);
}

static void showFamilies(const int counts[CF_COUNT],
                         const int typical[CF_COUNT], int total) {
  s_step = DBP_FAMILY;
  char title[64];
  listTitle(title, sizeof(title));
  setTitle(title);
  lv_obj_t *body = newBody(DBP_BODY_Y, DBP_BODY_H);
  caption(body, T(STR_DBPICK_COLOR_TITLE));
  for (int f = 0; f < CF_COUNT; f++)
    if (counts[f] > 0)
      familyTile(body, f, counts[f], typical[f]);
  lv_obj_t *all =
      tile(body, DBP_FAM_TILE_W, DBP_FAM_TILE_H, NAV_FAMILY, CF_COUNT);
  char text[24];
  snprintf(text, sizeof(text), T(STR_DBPICK_ALL), total);
  tileText(all, text, &s_st_text, LV_ALIGN_CENTER, 0);
}

// ------------------------------------------------------------
//  Step 5: the entries
// ------------------------------------------------------------

static void weightText(int grams, char *out, size_t out_size) {
  if (grams <= 0) {
    out[0] = '\0';
    return;
  }
  if (grams % DBP_GRAMS_PER_KG == 0)
    snprintf(out, out_size, "%d kg", grams / DBP_GRAMS_PER_KG);
  else if (grams > DBP_GRAMS_PER_KG)
    snprintf(out, out_size, "%.1f kg", grams / (float)DBP_GRAMS_PER_KG);
  else
    snprintf(out, out_size, "%d g", grams);
}

// "1 kg", or "1 kg / 3 kg" for a filament sold in more than one size.
static void sizesText(int first, int n, char *out, size_t out_size) {
  out[0] = '\0';
  for (int k = 0; k < n; k++) {
    char w[12];
    weightText(fdbEntry(first + k)->weight_g, w, sizeof(w));
    const size_t used = strlen(out);
    snprintf(out + used, out_size - used, "%s%s", used ? " / " : "", w);
  }
}

static void entryRow(lv_obj_t *body, int first, int n) {
  const FdbEntry *e = fdbEntry(first);
  lv_obj_t *row = tile(body, DBP_ROW_W, DBP_ROW_H, NAV_ENTRY, first);
  lv_obj_t *sw = swatch(row, DBP_ROW_SWATCH, DBP_ROW_SWATCH, *e);
  lv_obj_align(sw, LV_ALIGN_LEFT_MID, DBP_GAP, 0);
  char shown[FDB_NAME_MAX];
  fdbEntryDisplayName(*e, fdbMaker(s_maker)->name, s_material, shown,
                      sizeof(shown));
  lv_obj_t *name = lv_label_create(row);
  lv_label_set_text(name, shown);
  lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
  lv_obj_set_width(name, DBP_ROW_NAME_W);
  lv_obj_add_style(name, &s_st_text_body, 0);
  lv_obj_align(name, LV_ALIGN_LEFT_MID, DBP_ROW_SWATCH + 3 * DBP_GAP, 0);
  char sizes[40];
  sizesText(first, n, sizes, sizeof(sizes));
  lv_obj_t *l = tileText(row, sizes, &s_st_text_soft, LV_ALIGN_RIGHT_MID, 0);
  lv_obj_set_width(l, DBP_ROW_SIZES_W);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
}

static void showEntries() {
  s_step = DBP_ENTRIES;
  char title[96];
  listTitle(title, sizeof(title));
  if (s_family >= 0) {
    const size_t used = strlen(title);
    snprintf(title + used, sizeof(title) - used, ": %s",
             T(FAMILY_TEXT[s_family]));
  }
  setTitle(title);
  lv_obj_t *body = newBody(DBP_BODY_Y, DBP_BODY_H);
  logLvMem("dbpick-entries/pre", 0);
  int rows = 0;
  for (int i = 0; i < fdbEntryCount();) {
    const int n = sizesFrom(i);
    if (inFamily(*fdbEntry(i))) {
      if (!lvPoolHasRoomForRow()) {
        logSDf("DbPick: LVGL pool low, list cut at %d", rows);
        break;
      }
      entryRow(body, i, n);
      rows++;
    }
    i += n;
  }
  logLvMem("dbpick-entries/post", rows);
}

static void showFamilyStep() {
  int counts[CF_COUNT], typical[CF_COUNT];
  const int total = countNames(counts, typical);
  s_family = -1;
  showFamilies(counts, typical, total);
}

// The list of one line, or of all: straight to it, or through the families
// first.
static void showLineList() {
  int counts[CF_COUNT], typical[CF_COUNT];
  s_family = -1;
  const int total = countNames(counts, typical);
  if (total == 0) {
    showMessage(T(STR_DBPICK_EMPTY));
    return;
  }
  s_family_step = total > DBP_FAMILY_MIN_ROWS;
  if (s_family_step)
    showFamilies(counts, typical, total);
  else
    showEntries();
}

// The list has come in: through the product lines where it has two or more.
static void showLoadedList() {
  s_line = -1;
  countLines();
  s_line_step = s_line_n >= 2;
  if (s_line_step)
    showLines();
  else
    showLineList();
}

// ------------------------------------------------------------
//  The size question
// ------------------------------------------------------------

static void closeSizeQuestion() {
  if (s_size)
    lv_obj_del(s_size);
  s_size = nullptr;
}

static void sizeButton(lv_obj_t *box, const char *text, int y, DbpNav nav,
                       int arg) {
  lv_obj_t *b = lv_btn_create(box);
  lv_obj_set_size(b, UI_POPUP_W - 2 * UI_CARD_ROW_X, DBP_SIZE_BTN_H);
  lv_obj_align(b, LV_ALIGN_TOP_MID, 0, y);
  lv_obj_set_style_radius(b, UI_RADIUS_BTN, 0);
  lv_obj_set_style_shadow_width(b, 0, 0);
  lv_obj_set_style_bg_color(
      b, lv_color_hex(nav == NAV_SIZE ? UI_COL_ROW : UI_COL_BAD_BG), 0);
  lv_obj_set_style_bg_color(b,
                            lv_color_hex(nav == NAV_SIZE
                                             ? UI_COL_ROW_PRESS_FILL
                                             : UI_COL_BAD_BG_PRESSED),
                            LV_STATE_PRESSED);
  lv_obj_add_event_cb(b, onNav, LV_EVENT_CLICKED, navData(nav, arg));
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, text);
  lv_obj_set_style_text_color(
      l, lv_color_hex(nav == NAV_SIZE ? UI_COL_INK : UI_COL_BAD_TEXT), 0);
  lv_obj_set_style_text_font(l, UI_FONT_TITLE, 0);
  lv_obj_center(l);
}

static void askSize(int first, int n) {
  if (n > DBP_SIZES_MAX)
    n = DBP_SIZES_MAX;
  const int box_h =
      UI_CARD_TITLE_Y + (n + 1) * (DBP_SIZE_BTN_H + DBP_GAP) + UI_CARD_ROW_X;
  s_size = lv_obj_create(s_scr);
  lv_obj_set_size(s_size, LV_HOR_RES, LV_VER_RES);
  lv_obj_set_pos(s_size, 0, 0);
  lv_obj_set_style_bg_color(s_size, lv_color_hex(UI_COL_SCRIM), 0);
  lv_obj_set_style_bg_opa(s_size, UI_OPA_SCRIM, 0);
  lv_obj_set_style_border_width(s_size, 0, 0);
  lv_obj_set_style_radius(s_size, 0, 0);
  lv_obj_clear_flag(s_size, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *box = lv_obj_create(s_size);
  lv_obj_set_size(box, UI_POPUP_W, box_h);
  lv_obj_center(box);
  lv_obj_set_style_bg_color(box, lv_color_hex(UI_COL_SURFACE), 0);
  lv_obj_set_style_border_color(box, lv_color_hex(UI_COL_POPUP_BORDER), 0);
  lv_obj_set_style_border_width(box, UI_SS(2), 0);
  lv_obj_set_style_radius(box, UI_RADIUS_BOX, 0);
  lv_obj_set_style_pad_all(box, 0, 0);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *title = lv_label_create(box);
  lv_label_set_text(title, T(STR_DBPICK_SIZE_TITLE));
  lv_obj_set_style_text_color(title, lv_color_hex(UI_COL_INK), 0);
  lv_obj_set_style_text_font(title, UI_FONT_HEADLINE, 0);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, UI_CARD_ICON_Y);
  int y = UI_CARD_TITLE_Y;
  for (int k = 0; k < n; k++, y += DBP_SIZE_BTN_H + DBP_GAP) {
    char w[12];
    weightText(fdbEntry(first + k)->weight_g, w, sizeof(w));
    sizeButton(box, w, y, NAV_SIZE, first + k);
  }
  sizeButton(box, T(STR_CANCEL), y, NAV_SIZE_CANCEL, 0);
}

// ------------------------------------------------------------
//  Opening, loading, closing
// ------------------------------------------------------------

void dbPickClose() {
  closeSizeQuestion();
  dbPickCoreClose();
  if (s_wait != FDB_JOB_NONE)
    linkWaitCardHide();
  s_wait = s_want = FDB_JOB_NONE;
  s_body = nullptr;
  s_strip = nullptr;
  s_title = nullptr;
  releaseScreen(&s_scr);
  s_step = DBP_CLOSED;
  // A load still running hands its PSRAM back once it is collected.
  fdbReleaseEntries();
}

// Starts the load the screen needs, or keeps it wanted for the next pass:
// the task cannot start while another load is still running.
static bool startJob(FdbJob job) {
  if (job == FDB_JOB_INDEX)
    return fdbStartIndex();
  if (job == FDB_JOB_PAIRS)
    return fdbStartPairs(fdbMaker(s_maker)->name);
  return fdbStartEntries(fdbMaker(s_maker)->name, s_material);
}

static void startLoad(FdbJob job) {
  const bool started = startJob(job);
  s_want = started ? FDB_JOB_NONE : job;
  if (!started) {
    // Busy with another load: again as soon as it is done. Refused while
    // idle: not before DBP_RETRY_MS.
    s_want_ms = fdbState() == FDB_IDLE ? millis() : 0;
    return;
  }
  s_wait = job;
  linkWaitCardShow();
  linkWaitCardTitle(T(STR_DBPICK_LOADING));
}

static void openPicker() {
  logSD("SHOW: DbPick");
  closeCopyEntryPopup();
  dbPickClose();
  initStyles();
  buildFrame();
  s_letter = -1;
  setTitle(T(STR_DBPICK_MAKER_TITLE));
  if (fdbIndexReady())
    showMakers();
  else
    startLoad(FDB_JOB_INDEX);
}

// An index the server says it has not got: an older Spoolman, or a FilaMan
// without its FilamentDB plugin. A database on another server than the
// backend (the Spoolman behind BamBuddy) that does not answer at all: BamBuddy
// knows it by an address the scale may not reach, such as a container's name.
static void showLoadFailure(FdbJob job, int code) {
  char text[160];
  const bool missing = job == FDB_JOB_INDEX && (code == 404 || code == 405);
  const bool elsewhere = job == FDB_JOB_INDEX && code < 0 &&
                         strcmp(backendFdbBaseUrl(), backendBaseUrl()) != 0;
  if (missing)
    copyT(text, sizeof(text),
          backendIsFilaMan() ? STR_DBPICK_FM_NO_PLUGIN
                             : STR_DBPICK_NEEDS_NEWER);
  else if (elsewhere)
    snprintf(text, sizeof(text), T(STR_DBPICK_SM_UNREACHABLE),
             backendFdbBaseUrl());
  else
    snprintf(text, sizeof(text), T(STR_DBPICK_FAILED), code);
  showMessage(text);
}

// A finished load: shown when the screen waits for it, dropped otherwise.
static void collectLoad() {
  if (fdbState() != FDB_DONE)
    return;
  const FdbJob job = fdbJob();
  const int code = fdbResultCode();
  const bool current = fdbResultCurrent();
  fdbTake();
  if (!s_scr) {
    fdbReleaseEntries();
    return;
  }
  if (job != s_wait)
    return;
  s_wait = FDB_JOB_NONE;
  linkWaitCardHide();
  if (code != 200 || !current) {
    logSDf("DbPick: load %d failed, code %d, current %d", (int)job, code,
           (int)current);
    // Back from the message leads to the makers.
    if (job == FDB_JOB_PAIRS)
      s_step = DBP_MATERIAL;
    showLoadFailure(job, code);
    return;
  }
  if (job == FDB_JOB_INDEX)
    showMakers();
  else if (job == FDB_JOB_PAIRS)
    showMaterials();
  else
    showLoadedList();
}

// ------------------------------------------------------------
//  The loop's part
// ------------------------------------------------------------

static void goBack() {
  switch (s_step) {
  case DBP_ENTRIES:
    if (s_family_step)
      showFamilyStep();
    else if (s_line_step)
      showLines();
    else
      showMaterials();
    break;
  case DBP_FAMILY:
    if (s_line_step)
      showLines();
    else
      showMaterials();
    break;
  case DBP_LINE:
    showMaterials();
    break;
  case DBP_MATERIAL:
    showMakers();
    break;
  default:
    dbPickClose();
    // Back to the copy popup the picker was opened from.
    showCopyEntryPopup();
    break;
  }
}

static void pickEntry(int i) {
  const FdbEntry *e = fdbEntry(i);
  if (!e)
    return;
  TagCreateInput in;
  fdbEntryToInput(*e, fdbMaker(s_maker)->name, s_material, &in);
  backendFdbCompleteInput(&in);
  logSDf("DbPick: %s %s \"%s\" %d g, id %s", in.vendor, in.material, e->name,
         e->weight_g, e->id);
  if (dbPickCoreAsk(&in))
    return;
  showTagCreatePopupFor(in);
}

static void runNav(DbpNav nav, int arg) {
  if (nav != NAV_OPEN && !s_scr)
    return;
  switch (nav) {
  case NAV_OPEN:
    openPicker();
    break;
  case NAV_CLOSE:
    dbPickClose();
    break;
  case NAV_BACK:
    goBack();
    break;
  case NAV_LETTER:
    showLetter(arg);
    break;
  case NAV_MAKER:
    s_maker = arg;
    // The FilamentDB names a maker's materials only when asked.
    if (fdbMakerHasPairs(arg))
      showMaterials();
    else
      startLoad(FDB_JOB_PAIRS);
    break;
  case NAV_MATERIAL: {
    const FdbPair *p = fdbPair(arg);
    if (!p)
      return;
    snprintf(s_material, sizeof(s_material), "%s", p->material);
    startLoad(FDB_JOB_ENTRIES);
    break;
  }
  case NAV_LINE:
    s_line = arg < s_line_n ? arg : -1;
    showLineList();
    break;
  case NAV_FAMILY:
    s_family = arg < CF_COUNT ? arg : -1;
    showEntries();
    break;
  case NAV_ENTRY: {
    const int n = sizesFrom(arg);
    if (n > 1)
      askSize(arg, n);
    else
      pickEntry(arg);
    break;
  }
  case NAV_SIZE:
    closeSizeQuestion();
    pickEntry(arg);
    break;
  case NAV_SIZE_CANCEL:
    closeSizeQuestion();
    break;
  default:
    break;
  }
}

void dbPickTick() {
  dbPickCoreTick();
  collectLoad();
  if (s_wait != FDB_JOB_NONE) {
    linkWaitCardBytes(fdbBytes());
    if (linkWaitCardCancelTake()) {
      // The step on screen stays; with none yet, back to the copy popup.
      // The load runs out on its own and is dropped when it arrives.
      logSD("DbPick: load cancelled");
      if (s_step == DBP_CLOSED)
        park(NAV_BACK, 0);
      linkWaitCardHide();
      s_wait = FDB_JOB_NONE;
    }
  }
  if (s_want != FDB_JOB_NONE && s_scr && fdbState() == FDB_IDLE &&
      (s_want_ms == 0 || millis() - s_want_ms >= DBP_RETRY_MS))
    startLoad(s_want);
  if (s_nav == NAV_NONE)
    return;
  const DbpNav nav = s_nav;
  const int arg = s_nav_arg;
  s_nav = NAV_NONE;
  runNav(nav, arg);
}
