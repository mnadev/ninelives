#pragma once

#include <pebble.h>

// Screen geometry and type, per display. Everything is drawn on a grid of
// PX-sized "art pixels" so the scene matches the 2x / 3x cat sprites. With
// FAR_CATS, the back-row cats use the smaller 2x "_far" images, which only
// those platforms ship.
//
// Text boxes are placed by their top edge; system fonts leave a few pixels of
// headroom above the glyphs, so the digits sit lower than the box suggests.

#define SCREEN_W PBL_DISPLAY_WIDTH
#define SCREEN_H PBL_DISPLAY_HEIGHT

#if defined(PBL_ROUND) && PBL_DISPLAY_WIDTH >= 260
// Pebble Round 2 (gabbro): 260x260 circle, sprites at 3x. The date row sits
// a little lower than chalk's, where the circle is wide enough for it.
#define PX 3
#define FAR_CATS
#define FONT_TIME FONT_KEY_LECO_42_NUMBERS
#define FONT_STATUS FONT_KEY_GOTHIC_18_BOLD
#define FONT_STEPS FONT_KEY_GOTHIC_24_BOLD
#define FONT_GOAL FONT_KEY_GOTHIC_18
#define FONT_BUBBLE FONT_KEY_GOTHIC_18_BOLD
#define STATUS_Y 24
#define STATUS_H 22
#define STATUS_ICON_Y (STATUS_Y + 7)
#define TIME_Y 37
#define TIME_H 50
#define TIME_DIGITS_H 44
#define GROUND_Y 177
#define PANEL_Y 201
// The circle is only this wide at the bar's row.
#define PANEL_ROW_W 124
#define PANEL_PAD ((SCREEN_W - PANEL_ROW_W) / 2)
#define STEPS_Y (PANEL_Y - 4)
#define STEPS_SMALL_DY 5
// The circle is about this wide at the steps row.
#define ROW1_W 170
#define LIVES_Y (PANEL_Y + 4)
#define BAR_Y (PANEL_Y + 28)
#define BAR_H 12
#define GOAL_Y (BAR_Y - 6)
#define CAT_MARGIN 18
#elif PBL_DISPLAY_HEIGHT >= 228
// Pebble Time 2 (emery): 200x228, sprites at 3x.
#define PX 3
#define FAR_CATS
#define FONT_TIME FONT_KEY_LECO_42_NUMBERS
#define FONT_STATUS FONT_KEY_GOTHIC_18_BOLD
#define FONT_STEPS FONT_KEY_GOTHIC_28_BOLD
#define FONT_GOAL FONT_KEY_GOTHIC_18
#define FONT_BUBBLE FONT_KEY_GOTHIC_18_BOLD
#define STATUS_Y -1
#define STATUS_H 22
#define STATUS_ICON_Y 6
#define TIME_Y 12
#define TIME_H 50
#define TIME_DIGITS_H 44
#define GROUND_Y 152
#define PANEL_Y 176
#define PANEL_PAD 8
#define STEPS_Y (PANEL_Y - 4)
#define STEPS_SMALL_DY 11
#define ROW1_W (SCREEN_W - 2 * PANEL_PAD)
#define LIVES_Y (PANEL_Y + 6)
#define BAR_Y (PANEL_Y + 32)
#define BAR_H 12
#define GOAL_Y (BAR_Y - 6)
#elif defined(PBL_ROUND)
// Pebble Time Round (chalk): 180x180 circle, sprites at 2x.
#define PX 2
#define FONT_TIME FONT_KEY_LECO_38_BOLD_NUMBERS
#define FONT_STATUS FONT_KEY_GOTHIC_14_BOLD
#define FONT_STEPS FONT_KEY_GOTHIC_18_BOLD
#define FONT_GOAL FONT_KEY_GOTHIC_14
#define FONT_BUBBLE FONT_KEY_GOTHIC_14_BOLD
#define STATUS_Y 13
#define STATUS_H 18
#define STATUS_ICON_Y (STATUS_Y + 5)
#define TIME_Y 22
#define TIME_H 44
#define TIME_DIGITS_H 40
#define GROUND_Y 122
#define PANEL_Y 140
// The circle is only this wide at the bar's row.
#define PANEL_ROW_W 86
#define PANEL_PAD ((SCREEN_W - PANEL_ROW_W) / 2)
#define STEPS_Y (PANEL_Y - 3)
#define STEPS_SMALL_DY 4
// The circle is about this wide at the steps row.
#define ROW1_W 118
#define LIVES_Y (PANEL_Y + 3)
#define BAR_Y (PANEL_Y + 21)
#define BAR_H 8
#define GOAL_Y (BAR_Y - 5)
#else
// Rectangular 144x168 (basalt, diorite, flint), sprites at 2x.
#define PX 2
#define FONT_TIME FONT_KEY_LECO_38_BOLD_NUMBERS
#define FONT_STATUS FONT_KEY_GOTHIC_14_BOLD
#define FONT_STEPS FONT_KEY_GOTHIC_24_BOLD
#define FONT_GOAL FONT_KEY_GOTHIC_14
#define FONT_BUBBLE FONT_KEY_GOTHIC_14_BOLD
#define STATUS_Y -2
#define STATUS_H 18
#define STATUS_ICON_Y 3
#define TIME_Y 8
#define TIME_H 44
#define TIME_DIGITS_H 40
#define GROUND_Y 110
#define PANEL_Y 128
#define PANEL_PAD 6
#define STEPS_Y (PANEL_Y - 4)
#define STEPS_SMALL_DY 10
#define ROW1_W (SCREEN_W - 2 * PANEL_PAD)
#define LIVES_Y (PANEL_Y + 5)
#define BAR_Y (PANEL_Y + 26)
#define BAR_H 8
#define GOAL_Y (BAR_Y - 5)
#endif

// The bottom of the clock's text box; speech bubbles stay below it. The
// digits and their shadow end TIME_DIGITS_H below TIME_Y, a few pixels higher.
#define CLOCK_BOTTOM (TIME_Y + TIME_H)
// While a Timeline Quick View covers the bottom of the screen, the clock moves
// up this far, pushing the date row off the top, to leave room for the cats.
// A round screen narrows too quickly at the top for that.
#define CLOCK_COMPACT_DY PBL_IF_ROUND_ELSE(0, STATUS_H - 2 * PX)

// Cats stand on two lanes of grass; the back lane is drawn first.
#define LANE_FRONT_Y (PANEL_Y - 2 * PX)
#define LANE_BACK_Y (PANEL_Y - 5 * PX)
// The top of the tallest back-row cat.
#define CATS_TOP_Y (LANE_BACK_Y - 20 * PX)
// Text in the sky (the temperature) stays above the tallest back-row cat.
#define SKY_LABEL_LOWEST_Y (CATS_TOP_Y - PX)
// How close cats may walk to the screen edges.
#ifndef CAT_MARGIN
#define CAT_MARGIN PBL_IF_ROUND_ELSE(12, 2)
#endif
