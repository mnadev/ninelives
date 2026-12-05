#pragma once

#include <pebble.h>
#include "game.h"
#include "scene.h"

// Date and battery along the top edge, with a crossed-out phone beside the
// battery while the phone is out of reach.
void hud_draw_status(GContext *ctx, const struct tm *now, BatteryChargeState battery,
                     bool connected, const ScenePalette *palette);
void hud_draw_clock(GContext *ctx, const struct tm *now, const ScenePalette *palette);
// The box the clock's digits sit in.
GRect hud_clock_rect(const struct tm *now);
// Steps, goal bar and lives along the bottom.
void hud_draw_panel(GContext *ctx, const GameState *state);
void hud_draw_battery(GContext *ctx, GPoint origin, BatteryChargeState battery);
GSize hud_battery_size(void);
