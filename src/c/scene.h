#pragma once

#include <pebble.h>
#include "sky.h"
#include "weather.h"

typedef struct {
  GColor sky_top;
  GColor sky_mid;
  GColor sky_low;
  GColor hills;
  GColor grass;
  GColor grass_light;
  GColor grass_dark;
  GColor text_shadow;
} ScenePalette;

// Everything the scene depends on for one frame.
typedef struct {
  SkyState sky;
  // WEATHER_UNKNOWN draws a clear sky.
  WeatherCondition condition;
  // Minutes since local midnight; clouds drift with it.
  int local_minute;
  // Stars twinkle only while the scene animates, stepped by `frame`.
  bool animating;
  uint16_t frame;
} SceneInput;

const ScenePalette *scene_palette(SkyPhase phase, WeatherCondition condition);

void scene_init(void);
// Where the sun or moon, or in grey weather the cloud in front of it, sits on
// the sky's arc: GRectZero when it would be behind the clock's digits, whose
// box is `clock`.
GRect scene_celestial_rect(const SceneInput *in, GRect clock);
// Sky with sun or moon, clouds or stars, then hills and grass. The sky keeps
// clear of `clock`, and the drifting clouds of `label` too: the temperature
// beside the sun or moon, or GRectZero for none.
void scene_draw(GContext *ctx, const SceneInput *in, GRect clock, GRect label);
