#pragma once

// Layout constants for the FilamentDB picker screen. Base values scale with
// UI_SX/UI_SY/UI_SS for 480x320 boards; HD builds (1024x600+) use wider tiles
// and larger touch targets.

// A list longer than this is cut by colour family first.
#define DBP_FAMILY_MIN_ROWS 20
// From this many makers on, a letter shows its makers instead of scrolling
// to them: the FilamentDB's 311 tiles would not fit the LVGL pool.
#define DBP_MAKER_FILTER_MIN 100
// Product lines a list is cut by (SUNLU PLA in the FilamentDB: 32).
#define DBP_LINES_MAX 48
// A load refused while idle (heap, task) is asked again this much later,
// not on every pass: each refusal writes a log line.
#define DBP_RETRY_MS 2000

// The frame: the header of the link lists, the list below it.
#if UI_IS_HD
#define DBP_HEAD_H 60
#define DBP_HEAD_BTN 46
#define DBP_BODY_Y 66
#define DBP_BODY_W (DISPLAY_W_PX - 48)
#define DBP_BODY_H (DISPLAY_H_PX - DBP_BODY_Y)
#define DBP_GAP 10
#define DBP_TILE_PAD 8
// Makers and materials: three roomy tiles a row.
#define DBP_TILE_W 314
#define DBP_TILE_H 62
#define DBP_MAT_TILE_H 70
// Colour families: four a row, a strip of the colour above name and count.
#define DBP_FAM_TILE_W 232
#define DBP_FAM_TILE_H 76
#define DBP_FAM_STRIP_H 14
// The letters above the makers.
#define DBP_LETTER_H 42
#define DBP_LETTER_W 60
#define DBP_LETTERS 27 // one for digits and the rest, then A-Z
// Entry rows.
#define DBP_ROW_W (DBP_BODY_W - 12)
#define DBP_ROW_H 62
#define DBP_ROW_SWATCH 28
#define DBP_ROW_NAME_W 680
#define DBP_ROW_SIZES_W 190 // "1 kg / 3 kg / 5 kg"
// The size question: a button per size.
#define DBP_SIZE_BTN_H 62
#else
#define DBP_HEAD_H UI_SY(52)
#define DBP_HEAD_BTN UI_SS(44)
#define DBP_BODY_Y (DBP_HEAD_H + UI_SY(4))
#define DBP_BODY_W UI_SX(460)
#define DBP_BODY_H (DISPLAY_H_PX - DBP_BODY_Y)
#define DBP_GAP UI_SS(4)
// Inside a tile: little, so "REDLINE FILAMENT" fits a third of the width.
#define DBP_TILE_PAD UI_SS(2)
// Makers and materials: three tiles a row.
#define DBP_TILE_W UI_SX(148)
#define DBP_TILE_H UI_SY(44)
#define DBP_MAT_TILE_H UI_SY(52)
// Colour families: four a row, a strip of the colour above name and count.
#define DBP_FAM_TILE_W UI_SX(110)
#define DBP_FAM_TILE_H UI_SY(56)
#define DBP_FAM_STRIP_H UI_SY(12)
// The letters above the makers.
#define DBP_LETTER_H UI_SY(36)
#define DBP_LETTER_W UI_SX(32)
#define DBP_LETTERS 27 // one for digits and the rest, then A-Z
// Entry rows.
#define DBP_ROW_W UI_SX(452)
#define DBP_ROW_H UI_SY(44)
#define DBP_ROW_SWATCH UI_SS(24)
#define DBP_ROW_NAME_W UI_SX(280)
#define DBP_ROW_SIZES_W UI_SX(120) // "1 kg / 3 kg / 5 kg"
// The size question: a button per size.
#define DBP_SIZE_BTN_H UI_SY(44)
#endif

#define DBP_SIZES_MAX 4
#define DBP_GRAMS_PER_KG 1000
