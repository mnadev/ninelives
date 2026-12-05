#pragma once

#include <pebble.h>
#include "game.h"
#include "scene.h"

// Date and battery along the top edge, with a crossed-out phone beside the
// battery while the phone is out of reach. Between them go the streak's flame
// from 2 days up and the heart rate when `bpm` isn't 0, each left out when the
// row has no room for it.
void hud_draw_status(GContext *ctx, const struct tm *now, BatteryChargeState battery,
                     bool connected, const ScenePalette *palette, int streak, int bpm);
void hud_draw_clock(GContext *ctx, const struct tm *now, const ScenePalette *palette);
// The box the clock's digits sit in.
GRect hud_clock_rect(const struct tm *now);
// The temperature beside the sun, moon or cloud at `beside`, clear of the
// clock and `avoid`, and no lower than `lowest_bottom`, above the cats;
// nothing when there's no room. Returns the box it drew, or GRectZero.
GRect hud_draw_temperature(GContext *ctx, GRect beside, int16_t degrees,
                           const ScenePalette *palette, GRect clock, GRect avoid,
                           int16_t lowest_bottom);
// Steps, goal bar and lives along the bottom.
void hud_draw_panel(GContext *ctx, const GameState *state);
void hud_draw_battery(GContext *ctx, GPoint origin, BatteryChargeState battery);
GSize hud_battery_size(void);
