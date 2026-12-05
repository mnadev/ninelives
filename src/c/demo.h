#pragma once

// Canned scenes for screenshots, compiled in only when building with
// `NINELIVES_DEMO=<first scene> pebble build`. A tap moves to the next scene.

#ifdef NINELIVES_DEMO

#include <pebble.h>
#include "game.h"
#include "weather.h"

void demo_init(void);
void demo_next(void);
const GameState *demo_state(void);
const GameSettings *demo_settings(void);
struct tm demo_now(void);
BatteryChargeState demo_battery(void);
bool demo_connected(void);
// 0: no speech bubble, 1: the mood word, 2: the steps still to go.
uint8_t demo_bubble(void);
// The scene's weather and sun times, on today's date.
WeatherNow demo_weather(void);

#endif
