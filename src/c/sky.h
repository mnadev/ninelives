#pragma once

#include <pebble.h>

typedef enum {
  SKY_NIGHT = 0,
  SKY_DAWN,
  SKY_DAY,
  SKY_DUSK,
  NUM_SKY_PHASES
} SkyPhase;

// Sunrise and sunset at the phone's location on the day they were looked up,
// as absolute Unix seconds; 0 when unknown.
typedef struct {
  time_t sunrise;
  time_t sunset;
} SunTimes;

// Where the day is: its phase, and the sun or moon's place on its arc, from 0
// as it rises to 1000 as it sets.
typedef struct {
  SkyPhase phase;
  bool sun_up;
  int16_t arc_permille;
} SkyState;

// Whether `sun` can place the sky at `now`: known, a plausible length of day,
// and no more than two weeks old.
bool sky_sun_times_usable(const SunTimes *sun, time_t now);
// The sky at `now`. Real sun times are moved by whole days to fit; without
// usable ones, a fixed schedule runs on the local clock (`local_minute`).
SkyState sky_state(time_t now, int local_minute, const SunTimes *sun);
// How wide the screen is across row `y`: the circle's chord on round screens.
int sky_screen_width_at(int y);
// Where a label goes beside `beside`, clear of the screen edges, the clock,
// `avoid` (GRectZero for nothing) and anything below `lowest_bottom`;
// GRectZero when there's no such place.
GRect sky_label_rect(GRect beside, GSize label, GRect clock, GRect avoid, int16_t lowest_bottom);
// Where a speech bubble of `size` goes: centred above `speaker` when that
// stays below `clock_bottom` and off `avoid` (the temperature), otherwise
// beside it, no higher than `clock_bottom`.
GRect sky_bubble_rect(GRect speaker, GSize size, int16_t clock_bottom, GRect avoid);
