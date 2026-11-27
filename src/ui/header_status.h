#pragma once

#include "ui/ui_scale.h"

// Widths of the two labels that share the status bar, in the order they sit:
// the status text on the left, the optional address on the right, hanging off
// the scan counter. They add up to what fits between the bullet and that
// counter, so a change to one has to be a change to the other.
//
// The port mode needs the extra 30 px - "192.168.4.100:7913" is about 113 px
// in font 12 and would otherwise be cut to "192.168.4.1...", which is exactly
// the thing that mode exists to show.
//
// An https address carries its scheme and needs 32 px more again:
// "https://192.168.4.100:8443" measures 152 px in font 12, plus 4 px of
// reserve. The status line keeps 245 px, which still holds its longest text,
// "Keine Verbindung zu BamBuddy" at 235 px in font 14, with a "#999" counter.
#if UI_IS_HD
#define HDR_IP_W 220
#define HDR_IP_W_PORT 260
#define HDR_IP_W_HTTPS 310
#define HDR_STATUS_W 620
#define HDR_STATUS_W_NARROW 580
#define HDR_STATUS_W_HTTPS 530
#else
#define HDR_IP_W UI_SX(94)
#define HDR_IP_W_PORT UI_SX(124)
#define HDR_IP_W_HTTPS UI_SX(156)
#define HDR_STATUS_W UI_SX(292)
#define HDR_STATUS_W_NARROW UI_SX(262)
#define HDR_STATUS_W_HTTPS UI_SX(245)
#endif

void updateHeaderStatus();

// Packs the header chips right to left with one gap each. Call after any
// change to their texts - updateHeaderStatus() does it itself.
void layoutHeaderChips();
